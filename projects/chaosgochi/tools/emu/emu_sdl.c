#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu.h"

static void usage(void)
{
    printf("Chaosgochi SDL2 emulator (240x240 x3, 30 FPS)\n"
           "Usage: chaosgochi_emu [options]\n"
           "  --assets PATH   assets.bin (default assets/chaosgochi/assets.bin)\n"
           "  --save PATH     save file (default chaosgochi_emu.sav)\n"
           "  --seed N        RNG seed для новой партии\n"
           "  --reset         не читать сейв, начать новую партию\n"
           "  --speed X       ускорение игрового времени эмулятора (1.0)\n"
           "  --mute          без звука\n"
           "  --selftest      автотест UI/ядра (без окна), коды возврата\n"
           "  --shots DIR     куда класть скриншоты BMP (--selftest)\n"
           "  --benchmark     замер скорости софтверного рендера\n"
           "  --help\n"
           "Keys: Left/Up=A, Right/Down=C, Space/Enter=B, Esc=quit.\n"
           "A+C (hold 1s) — отмена игры. B hold 1s — назад/молитва;\n"
           "в Молитве B hold 3s — обряд; в Когитаторе на СБРОС B hold 2s.\n");
}

int main(int argc, char **argv)
{
    Emu e;
    uint16_t *fb;
    const char *assets = "assets/chaosgochi/assets.bin";
    const char *save = "chaosgochi_emu.sav";
    const char *shots = "build/emu_shots";
    int reset = 0, selftest = 0, bench = 0, mute = 0, i;
    uint64_t seed = 0x5EED1234u;
    float speed = 1.0f;
    int rc;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); return 0; }
        else if (!strcmp(argv[i], "--assets") && i + 1 < argc) assets = argv[++i];
        else if (!strcmp(argv[i], "--save") && i + 1 < argc) save = argv[++i];
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shots = argv[++i];
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc) speed = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--reset")) reset = 1;
        else if (!strcmp(argv[i], "--mute")) mute = 1;
        else if (!strcmp(argv[i], "--selftest")) selftest = 1;
        else if (!strcmp(argv[i], "--benchmark")) bench = 1;
        else { fprintf(stderr, "unknown arg: %s\n", argv[i]); usage(); return 2; }
    }
    fb = (uint16_t *)malloc(sizeof(uint16_t) * EMU_W * EMU_H);
    if (!fb) return 1;
    emu_init(&e, seed, (selftest || bench) ? "" : save, (selftest || bench) ? 1 : reset,
             1, assets, speed);
    e.muted = mute;
    if (selftest) {
        rc = emu_selftest(&e, shots);
        emu_assets_free(&e.assets);
        free(fb);
        return rc;
    }
    if (bench) {
        rc = emu_benchmark(&e, 3, fb);
        emu_assets_free(&e.assets);
        free(fb);
        return rc;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        free(fb);
        return 1;
    }
    {
        SDL_Window *win;
        SDL_Renderer *ren;
        SDL_Texture *tex;
        Uint32 last, start;
        int frames = 0;

        win = SDL_CreateWindow("Chaosgochi", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               EMU_W * EMU_SCALE, EMU_H * EMU_SCALE, 0);
        if (!win) {
            fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
            SDL_Quit();
            free(fb);
            return 1;
        }
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        if (!ren) {
            fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
            SDL_DestroyWindow(win);
            SDL_Quit();
            free(fb);
            return 1;
        }
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
                                EMU_W, EMU_H);
        if (!tex) {
            fprintf(stderr, "SDL_CreateTexture: %s\n", SDL_GetError());
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            free(fb);
            return 1;
        }
        emu_audio_open(&e);
        last = SDL_GetTicks();
        start = last;
        while (!e.quit) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) e.quit = 1;
                else if (ev.type == SDL_KEYDOWN || ev.type == SDL_KEYUP) {
                    int down = ev.type == SDL_KEYDOWN ? 1 : 0;
                    int b = -1;
                    if (ev.key.repeat) continue;
                    switch (ev.key.keysym.sym) {
                    case SDLK_ESCAPE: if (down) e.quit = 1; break;
                    case SDLK_LEFT: case SDLK_UP: b = EMU_BTN_A; break;
                    case SDLK_RIGHT: case SDLK_DOWN: b = EMU_BTN_C; break;
                    case SDLK_SPACE: case SDLK_RETURN: b = EMU_BTN_B; break;
                    default: break;
                    }
                    if (b >= 0) {
                        if (down) emu_press(&e, b);
                        else emu_release(&e, b);
                    }
                }
            }
            {
                Uint32 now = SDL_GetTicks();
                Uint32 dt = now - last;
                last = now;
                if (dt > 100u) dt = 100u;
                emu_update(&e, dt);
            }
            emu_render(&e, fb);
            SDL_UpdateTexture(tex, NULL, fb, EMU_W * (int)sizeof(uint16_t));
            SDL_RenderCopy(ren, tex, NULL, NULL);
            SDL_RenderPresent(ren);
            frames++;
            {
                Uint32 spent = SDL_GetTicks() - last;
                if (spent < 33u) SDL_Delay(33u - spent);
            }
        }
        printf("frames %d, uptime %.1f s\n", frames, (SDL_GetTicks() - start) / 1000.0);
        emu_save(&e);
        emu_audio_close(&e);
        SDL_DestroyTexture(tex);
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
    }
    SDL_Quit();
    emu_assets_free(&e.assets);
    free(fb);
    return 0;
}
