/* SPDX-License-Identifier: GPL-3.0-only */
/* OMNI project: one flash object (OBJ_PROJ). A project of another format, or none, gives the
 * defaults. Part of the unity build, after app.h. */
project_t proj;

/* the factory chord buttons, left to right, in C: the primary chords on the first group of three,
 * their relative minors on the next two, then the dominants that lead into them */
static const uint8_t PAD_ROOT[NPADS] = {5, 0, 7, 2, 9, 4, 7, 4, 2, 10, 9};
static const uint8_t PAD_TYPE[NPADS] = {CH_MAJ, CH_MAJ, CH_MAJ, CH_MIN, CH_MIN, CH_MIN, CH_7, CH_7, CH_7, CH_MAJ,
                                        CH_7};

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = om_param_info(i)->def;
    for (i = 0; i < NPADS; i++) {
        proj.pad_root[i] = PAD_ROOT[i];
        proj.pad_type[i] = PAD_TYPE[i];
    }
    proj.leds = 1;
    proj.user_len[0] = proj.user_len[1] = 32;
}

/* an older project is the same, but its parameter list was shorter: sixteen in formats 1 and 2, twenty-four in 3,
 * twenty-eight in 4, thirty-five in 5, forty-five in 6. */
static int proj_npar(uint32_t format)
{
    return format == 6u ? 45 : format == 5u ? 35 : format == 4u ? 28 : format == 3u ? 24 : 16;
}

static int project_valid(void)
{
    int i;
    if (proj.magic != PROJ_MAGIC || proj.format != PROJ_FORMAT)
        return 0;
    for (i = 0; i < P_NPARAMS; i++) {
        const om_param_t *p = om_param_info(i);
        if (proj.par[i] < p->lo || proj.par[i] > p->hi)
            return 0;
    }
    for (i = 0; i < NPADS; i++)
        if (proj.pad_root[i] > 11u || proj.pad_type[i] >= CH_NTYPES)
            return 0;
    if (proj.strings > 1u)                       /* (a project from before Strings has 0 here: Ring) */
        proj.strings = 0;
    if (proj.kit >= OM_NKITS)
        proj.kit = 0;
    for (i = 0; i < OM_NUSER; i++) {
        int s;
        if (proj.user_len[i] != 16u && proj.user_len[i] != 24u && proj.user_len[i] != 32u)
            proj.user_len[i] = 32;
        for (s = 0; s < 32; s++)
            proj.user_drum[i][s] &= 0x1Fu;
    }
    if (proj.prog_n > OM_PROG_MAX || proj.prog_len > OM_PROG_MAX) {
        proj.prog_n = proj.prog_len = 0;
    } else {
        for (i = 0; i < proj.prog_n; i++)
            if (proj.prog[i][0] >= OM_PROG_MAX || proj.prog[i][1] > 11u || proj.prog[i][2] >= CH_NTYPES)
                proj.prog_n = proj.prog_len = 0;
    }
    return 1;
}

/* an older project, as loaded into the front of proj (the parameters first, then the rest, as now): its settings
 * are kept, the parameters it lacks take their defaults */
static int project_migrate(void)
{
    uint8_t raw[sizeof proj], pr[NPADS], pt[NPADS], hold, sync, leds, strings;
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    int i, n;
    memcpy(raw, &proj, sizeof raw);
    memcpy(&magic, raw, 4);
    memcpy(&format, raw + 4, 4);
    if (magic != PROJ_MAGIC || format < 1u || format >= PROJ_FORMAT)
        return 0;
    n = proj_npar(format);
    for (i = 0; i < n; i++) {
        const om_param_t *p = om_param_info(i);
        memcpy(&par[i], raw + 8 + 2 * i, 2);
        if (format == 1u && i == P_CREV)         /* 0.1: that slot was Lo-fi (0 / 1) */
            par[i] = p->def;
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    memcpy(pr, raw + 8 + 2 * n, NPADS);
    memcpy(pt, raw + 8 + 2 * n + NPADS, NPADS);
    hold = raw[8 + 2 * n + 2 * NPADS];
    sync = raw[8 + 2 * n + 2 * NPADS + 1];
    leds = raw[8 + 2 * n + 2 * NPADS + 2];
    strings = raw[8 + 2 * n + 2 * NPADS + 3];
    for (i = 0; i < NPADS; i++)
        if (pr[i] > 11u || pt[i] >= CH_NTYPES)
            return 0;
    project_defaults();                          /* the parameters it lacks: their defaults */
    for (i = 0; i < n; i++)
        proj.par[i] = par[i];
    memcpy(proj.pad_root, pr, NPADS);
    memcpy(proj.pad_type, pt, NPADS);
    proj.hold = hold;
    proj.sync = sync;
    proj.leds = leds;
    proj.strings = strings > 1u ? 0u : strings;
    return 1;
}

int project_load(void)
{
    int n;
    memset(&proj, 0, sizeof proj);
    n = plat_store_load(OBJ_PROJ, &proj, sizeof proj);
    if (n >= 8 && project_valid())
        return 0;
    if (n >= 8 && project_migrate())
        return 0;
    project_defaults();
    return -1;
}

static void project_pull(void);
int project_save(void)
{
    project_pull();
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < OM_NUSER; i++) {                   /* the user's drum patterns, and the chord loop, into the engine: */
        om_user(i)->len = proj.user_len[i];            /* before the parameters, so a Chord loop saved as Play finds its */
        memcpy(om_user(i)->drum, proj.user_drum[i], 32);   /* chords */
    }
    om_prog_load((const uint8_t(*)[3])proj.prog, proj.prog_n, proj.prog_len);
    for (i = 0; i < P_NPARAMS; i++)
        om_set(i, proj.par[i]);
    om_strings(proj.strings);
}
/* what the engine holds (the patterns being edited, the chords recorded) goes into the project, to be saved */
static void project_pull(void)
{
    int i;
    for (i = 0; i < OM_NUSER; i++) {
        proj.user_len[i] = om_user(i)->len;
        memcpy(proj.user_drum[i], om_user(i)->drum, 32);
    }
    {
        int len = 0;
        proj.prog_n = (uint8_t)om_prog_get(proj.prog, &len);
        proj.prog_len = (uint8_t)len;
    }
}
