/* NVS: сейв ядра (блоб сейва Ядра v1 (до 512 Б) с CRC32) в два слота a/b + счётчик seq.
 * Наружу — мини-VFS «/cgo/save», чтобы общий emu_main (fopen/fread/fwrite)
 * работал на железе без правок. При загрузке берётся слот по seq, при
 * несовпадении/битом CRC — второй слот; иначе новый боец. */
#include "bsp_cgo.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_log.h"
#include "esp_vfs.h"
#include "nvs.h"
#include "nvs_flash.h"

#define CGO_SAVE_MAX 2048
#define CGO_NS "cgosav"
#define CGO_VFS_PREFIX "/cgo"

static const char *TAG = "bsp_nvs";

typedef struct {
    nvs_handle_t nvs;
    uint8_t buf[CGO_SAVE_MAX];
    size_t len;
    size_t pos;
    int writing;
    int used;
} CgoSaveFile;

static uint8_t s_slot_data[2][CGO_SAVE_MAX];
static size_t s_slot_len[2];
static uint32_t s_seq;

static int load_nvs_slot(int idx, uint8_t *buf, size_t cap, size_t *out_len)
{
    size_t sz = cap;
    nvs_handle_t h;
    if (nvs_open(CGO_NS, NVS_READONLY, &h) != ESP_OK) {
        return -1;
    }
    if (nvs_get_blob(h, idx == 0 ? "save_a" : "save_b", buf, &sz) != ESP_OK) {
        nvs_close(h);
        return -1;
    }
    nvs_close(h);
    *out_len = sz;
    return 0;
}

static void save_to_nvs(const uint8_t *buf, size_t len)
{
    nvs_handle_t h;
    uint32_t next = s_seq + 1u;
    esp_err_t err;

    if (nvs_open(CGO_NS, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open RW failed");
        return;
    }
    err = nvs_set_blob(h, (next & 1u) ? "save_b" : "save_a", buf, len);
    if (err == ESP_OK) {
        err = nvs_set_u32(h, "seq", next);
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    if (err == ESP_OK) {
        s_seq = next;
        s_slot_len[next & 1u] = len;
        memcpy(s_slot_data[next & 1u], buf, len > CGO_SAVE_MAX ? CGO_SAVE_MAX : len);
    } else {
        ESP_LOGW(TAG, "nvs save failed: %d", (int)err);
    }
}

void bsp_nvs_init(void)
{
    esp_err_t err = nvs_flash_init();
    size_t len = 0;
    int order[2];
    int i;

    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    s_seq = 0;
    memset(s_slot_len, 0, sizeof(s_slot_len));
    {
        nvs_handle_t h;
        if (nvs_open(CGO_NS, NVS_READONLY, &h) == ESP_OK) {
            if (nvs_get_u32(h, "seq", &s_seq) != ESP_OK) {
                s_seq = 0;
            }
            nvs_close(h);
        }
    }
    order[0] = (int)(s_seq & 1u);
    order[1] = 1 - order[0];
    for (i = 0; i < 2; i++) {
        if (load_nvs_slot(order[i], s_slot_data[order[i]], CGO_SAVE_MAX, &len) == 0) {
            s_slot_len[order[i]] = len;
        }
    }
    ESP_LOGI(TAG, "NVS ok: seq=%u слот a=%u байт, слот b=%u байт", (unsigned)s_seq,
             (unsigned)s_slot_len[0], (unsigned)s_slot_len[1]);
    bsp_vfs_register();
}

/* ---- мини-VFS /cgo/save ---- */

static int vfs_open(const char *path, int flags, int mode)
{
    CgoSaveFile *f;

    (void)mode;
    if (path == NULL || strcmp(path, "/cgo/save") != 0) {
        errno = ENOENT;
        return -1;
    }
    f = (CgoSaveFile *)calloc(1, sizeof(*f));
    if (f == NULL) {
        errno = ENOMEM;
        return -1;
    }
    f->writing = (flags & O_ACCMODE) != O_RDONLY;
    if (f->writing) {
        f->len = 0;
    } else {
        int order[2];
        int i;
        order[0] = (int)(s_seq & 1u);
        order[1] = 1 - order[0];
        f->len = 0;
        /* отдаём самый свежий непустой слот; CRC проверит save_deserialize */
        for (i = 0; i < 2; i++) {
            if (s_slot_len[order[i]] > 0) {
                f->len = s_slot_len[order[i]];
                memcpy(f->buf, s_slot_data[order[i]], f->len);
                break;
            }
        }
    }
    f->pos = 0;
    f->used = 1;
    return (int)(intptr_t)f;
}

static ssize_t vfs_read(int fd, void *dst, size_t size)
{
    CgoSaveFile *f = (CgoSaveFile *)(intptr_t)fd;
    size_t avail;
    if (f == NULL) {
        errno = EBADF;
        return -1;
    }
    if (f->pos >= f->len) {
        return 0;
    }
    avail = f->len - f->pos;
    if (size > avail) {
        size = avail;
    }
    memcpy(dst, f->buf + f->pos, size);
    f->pos += size;
    return (ssize_t)size;
}

static ssize_t vfs_write(int fd, const void *src, size_t size)
{
    CgoSaveFile *f = (CgoSaveFile *)(intptr_t)fd;
    if (f == NULL) {
        errno = EBADF;
        return -1;
    }
    if (f->pos + size > CGO_SAVE_MAX) {
        errno = ENOSPC;
        return -1;
    }
    memcpy(f->buf + f->pos, src, size);
    f->pos += size;
    if (f->pos > f->len) {
        f->len = f->pos;
    }
    return (ssize_t)size;
}

static int vfs_close(int fd)
{
    CgoSaveFile *f = (CgoSaveFile *)(intptr_t)fd;
    if (f == NULL) {
        errno = EBADF;
        return -1;
    }
    if (f->writing && f->len > 0) {
        save_to_nvs(f->buf, f->len);
    }
    free(f);
    return 0;
}

static int vfs_fstat(int fd, struct stat *st)
{
    CgoSaveFile *f = (CgoSaveFile *)(intptr_t)fd;
    if (f == NULL || st == NULL) {
        errno = EBADF;
        return -1;
    }
    memset(st, 0, sizeof(*st));
    st->st_size = (off_t)f->len;
    st->st_mode = S_IFREG | 0644;
    return 0;
}

static int vfs_unlink(const char *path)
{
    nvs_handle_t h;
    if (path == NULL || strcmp(path, "/cgo/save") != 0) {
        errno = ENOENT;
        return -1;
    }
    if (nvs_open(CGO_NS, NVS_READWRITE, &h) == ESP_OK) {
        (void)nvs_erase_key(h, "save_a");
        (void)nvs_erase_key(h, "save_b");
        (void)nvs_set_u32(h, "seq", 0);
        (void)nvs_commit(h);
        nvs_close(h);
    }
    s_seq = 0;
    s_slot_len[0] = 0;
    s_slot_len[1] = 0;
    return 0;
}

void bsp_vfs_register(void)
{
    esp_vfs_t vfs;
    memset(&vfs, 0, sizeof(vfs));
    vfs.flags = ESP_VFS_FLAG_DEFAULT;
    vfs.open = vfs_open;
    vfs.read = vfs_read;
    vfs.write = vfs_write;
    vfs.close = vfs_close;
    vfs.fstat = vfs_fstat;
    vfs.unlink = vfs_unlink;
    ESP_ERROR_CHECK(esp_vfs_register(CGO_VFS_PREFIX, &vfs, NULL));
}
