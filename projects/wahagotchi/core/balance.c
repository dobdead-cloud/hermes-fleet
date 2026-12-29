#include "balance.h"

#include <stdio.h>

static int bal_clamp_mission(int mission_no)
{
    if (mission_no < 1) {
        return 1;
    }
    return mission_no;
}

int wah_bal_total(int mission_no)
{
    int m = bal_clamp_mission(mission_no);

    return 6 + 2 * m;
}

int wah_bal_wave(int mission_no)
{
    int m = bal_clamp_mission(mission_no);

    return 4 + m / 4;
}

int wah_bal_start_extra(int mission_no)
{
    int m = bal_clamp_mission(mission_no);

    return m / 3;
}

int wah_bal_ambush(int mission_no)
{
    int m = bal_clamp_mission(mission_no);
    int want = 1 + (m - 1) / 5;

    if (want < 1) {
        want = 1;
    }
    if (want > 4) {
        want = 4;
    }
    return want;
}

int wah_bal_traps(int w, int h)
{
    if (w <= 0 || h <= 0) {
        return 0;
    }
    return 4 + (w + h) / 20;
}

int wah_bal_threat_line(int mission_no, char *out, int out_sz)
{
    int n;

    if (out == NULL || out_sz <= 0) {
        return 0;
    }
    n = snprintf(out, (size_t)out_sz, "УГРОЗА: волна %d · засад %d",
                 wah_bal_wave(mission_no), wah_bal_ambush(mission_no));
    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    return n;
}
