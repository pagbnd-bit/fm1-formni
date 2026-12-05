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
}

/* the project as format 1 and 2 saved it: sixteen parameters, then the rest as now */
#define PROJ_V2_NPAR 16
typedef struct {
    uint32_t magic, format;
    int16_t par[PROJ_V2_NPAR];
    uint8_t pad_root[NPADS], pad_type[NPADS];
    uint8_t hold, sync, leds, strings;
    uint8_t rsv[12];
} project_v2_t;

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
    return 1;
}

/* an older project, as loaded into the front of proj: its settings are kept, the new parameters get their defaults */
static int project_migrate(void)
{
    project_v2_t old;
    int i;
    memcpy(&old, &proj, sizeof old);
    if (old.magic != PROJ_MAGIC || (old.format != 2u && old.format != 1u))
        return 0;
    for (i = 0; i < PROJ_V2_NPAR; i++) {
        const om_param_t *p = om_param_info(i);
        if (old.format == 1u && i == P_CREV)     /* 0.1: that slot was Lo-fi (0 / 1) */
            old.par[i] = p->def;
        if (old.par[i] < p->lo || old.par[i] > p->hi)
            return 0;
    }
    for (i = 0; i < NPADS; i++)
        if (old.pad_root[i] > 11u || old.pad_type[i] >= CH_NTYPES)
            return 0;
    project_defaults();                          /* the new parameters: their defaults */
    for (i = 0; i < PROJ_V2_NPAR; i++)
        proj.par[i] = old.par[i];
    memcpy(proj.pad_root, old.pad_root, sizeof proj.pad_root);
    memcpy(proj.pad_type, old.pad_type, sizeof proj.pad_type);
    proj.hold = old.hold;
    proj.sync = old.sync;
    proj.leds = old.leds;
    proj.strings = old.strings > 1u ? 0u : old.strings;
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

int project_save(void) { return plat_store_save(OBJ_PROJ, &proj, sizeof proj); }

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        om_set(i, proj.par[i]);
    om_strings(proj.strings);
}
