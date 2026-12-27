// Shared Fontconfig face lookup for text_linux.c and wgpu_linux.c (header-only so wgpu_linux.c
// need not link text_linux.c).
#ifndef BLOOD_UI_FC_LINUX_H
#define BLOOD_UI_FC_LINUX_H

#include <fontconfig/fontconfig.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static inline bool ui_fc_name_matches(FcPattern *m, const char *object, const char *want) {
    FcChar8 *got = NULL;
    for (int i = 0; FcPatternGetString(m, object, i, &got) == FcResultMatch; i++) {
        if (got && strcasecmp((const char *)got, want) == 0) return true;
    }
    return false;
}

static inline bool ui_fc_copy_file(
    FcPattern *m, char *path, size_t cap, int *index_out, size_t *len_out
) {
    FcChar8 *file = NULL;
    int face_ix = 0;
    if (FcPatternGetString(m, FC_FILE, 0, &file) != FcResultMatch || !file) return false;
    if (FcPatternGetInteger(m, FC_INDEX, 0, &face_ix) != FcResultMatch) face_ix = 0;
    int nw = snprintf(path, cap, "%s", (const char *)file);
    if (nw <= 0 || (size_t)nw >= cap) return false;
    if (index_out) *index_out = face_ix;
    if (len_out) *len_out = (size_t)nw;
    return true;
}

// Both hosts load only (file, index) without applying FC_MATRIX, FC_EMBOLDEN, or
// FC_FONT_VARIATIONS, so reject upright, sheared, variation-dependent, and (for semibold+)
// lighter or synthetically emboldened matches. Named instances keep FC_VARIABLE=false and
// encode the instance in FC_INDEX >> 16, which FT_New_Face applies directly.
static inline bool ui_fc_has_real_slant(FcPattern *m, int want_weight) {
    int got = FC_SLANT_ROMAN;
    FcMatrix *mat = NULL;
    if (FcPatternGetInteger(m, FC_SLANT, 0, &got) != FcResultMatch || got <= FC_SLANT_ROMAN)
        return false;
    if (FcPatternGetMatrix(m, FC_MATRIX, 0, &mat) == FcResultMatch && mat && mat->xy != 0.0)
        return false;
#ifdef FC_FONT_VARIATIONS
    FcChar8 *vars = NULL;
    for (int i = 0; FcPatternGetString(m, FC_FONT_VARIATIONS, i, &vars) == FcResultMatch; i++) {
        if (vars && vars[0] != '\0') return false;
    }
#endif
#ifdef FC_VARIABLE
    FcBool is_var = FcFalse;
    if (FcPatternGetBool(m, FC_VARIABLE, 0, &is_var) == FcResultMatch && is_var == FcTrue)
        return false;
#endif
    if (want_weight >= FC_WEIGHT_SEMIBOLD) {
        double got_w = 0.0;
        FcBool emb = FcFalse;
        if (FcPatternGetDouble(m, FC_WEIGHT, 0, &got_w) != FcResultMatch ||
            got_w < (double)FC_WEIGHT_SEMIBOLD)
            return false;
        if (FcPatternGetBool(m, FC_EMBOLDEN, 0, &emb) == FcResultMatch && emb == FcTrue)
            return false;
    }
    return true;
}

// Matches a family at 'weight' and 'slant'; 'exact' requires FC_FAMILY to equal 'name'.
static inline bool ui_fc_find_family(
    const char *name, int weight, int slant, bool exact,
    char *path, size_t cap, int *index_out, size_t *len_out
) {
    FcPattern *pat = FcPatternBuild(NULL, FC_FAMILY, FcTypeString, (const FcChar8 *)name,
                                    FC_WEIGHT, FcTypeInteger, weight, (char *)NULL);
    if (!pat) return false;
    if (slant != FC_SLANT_ROMAN) FcPatternAddInteger(pat, FC_SLANT, slant);
    FcConfigSubstitute(NULL, pat, FcMatchPattern);
    FcDefaultSubstitute(pat);
    FcResult res = FcResultNoMatch;
    FcPattern *m = FcFontMatch(NULL, pat, &res);
    bool ok = m && (!exact || ui_fc_name_matches(m, FC_FAMILY, name)) &&
              (slant == FC_SLANT_ROMAN || ui_fc_has_real_slant(m, weight)) &&
              ui_fc_copy_file(m, path, cap, index_out, len_out);
    if (m) FcPatternDestroy(m);
    FcPatternDestroy(pat);
    return ok;
}

// Uses FcFontList (without FC_WEIGHT) so pattern substitution cannot inject a default FC_FAMILY
// that outranks FC_POSTSCRIPT_NAME in FcFontMatch.
static inline bool ui_fc_find_postscript(
    const char *name, char *path, size_t cap, int *index_out, size_t *len_out
) {
    FcPattern *pat = FcPatternBuild(NULL, FC_POSTSCRIPT_NAME, FcTypeString, (const FcChar8 *)name,
                                    (char *)NULL);
    FcObjectSet *os = pat ? FcObjectSetBuild(FC_FILE, FC_INDEX, FC_POSTSCRIPT_NAME, (char *)NULL)
                          : NULL;
    FcFontSet *fs = os ? FcFontList(NULL, pat, os) : NULL;
    bool ok = false;
    for (int i = 0; fs && !ok && i < fs->nfont; i++) {
        ok = ui_fc_name_matches(fs->fonts[i], FC_POSTSCRIPT_NAME, name) &&
             ui_fc_copy_file(fs->fonts[i], path, cap, index_out, len_out);
    }
    if (fs) FcFontSetDestroy(fs);
    if (os) FcObjectSetDestroy(os);
    if (pat) FcPatternDestroy(pat);
    return ok;
}

// Resolves a non-path face spec: exact family, exact PostScript name, then a generic alias
// ("monospace", "sans-serif", "serif", "system-ui") with optional ":italic" or ":oblique".
static inline bool ui_fc_resolve_name(
    const char *name, int weight, char *path, size_t cap, int *index_out, size_t *len_out
) {
    if (ui_fc_find_family(name, weight, FC_SLANT_ROMAN, true, path, cap, index_out, len_out) ||
        ui_fc_find_postscript(name, path, cap, index_out, len_out))
        return true;
    const char *colon = strchr(name, ':');
    size_t n = colon ? (size_t)(colon - name) : strlen(name);
    int slant = FC_SLANT_ROMAN;
    if (colon) {
        if (strcasecmp(colon + 1, "italic") == 0) slant = FC_SLANT_ITALIC;
        else if (strcasecmp(colon + 1, "oblique") == 0) slant = FC_SLANT_OBLIQUE;
        else return false;
    }
    static const char *const generics[] = { "monospace", "sans-serif", "serif", "system-ui" };
    for (size_t i = 0; i < 4u; i++) {
        if (strlen(generics[i]) == n && strncasecmp(name, generics[i], n) == 0)
            return ui_fc_find_family(generics[i], weight, slant, false,
                                     path, cap, index_out, len_out);
    }
    return false;
}

#endif
