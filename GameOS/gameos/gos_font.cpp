#include<inttypes.h>
#include <stdio.h>
// errno + strerror
#include <errno.h>
#include <string.h>

#include "gameos.hpp"
#include "gos_font.h"

bool gos_load_glyphs(const char* glyphFile, gosGlyphInfo& gi)
{
    FILE* glyph_info = fopen(glyphFile, "rb");
    if(!glyph_info) {
        int last_err = errno;
        SPEW(("fopen: %s\n", strerror(last_err)));
        return false;
    }

    // A short header or glyph table fails the load: the old loop never
    // finished on a truncated file (remaster 1da436b0c)
    bool ok =
        fread(&gi.num_glyphs_, sizeof(gi.num_glyphs_), 1, glyph_info) == 1 &&
        fread(&gi.start_glyph_, sizeof(gi.start_glyph_), 1, glyph_info) == 1 &&
        fread(&gi.max_advance_, sizeof(gi.max_advance_), 1, glyph_info) == 1 &&
        fread(&gi.font_ascent_, sizeof(gi.font_ascent_), 1, glyph_info) == 1 &&
        fread(&gi.font_line_skip_, sizeof(gi.font_line_skip_), 1, glyph_info) == 1;

    // the glyph table must fit in what is left of the file
    if (ok) {
        const long header_end = ftell(glyph_info);
        ok = header_end >= 0 && fseek(glyph_info, 0, SEEK_END) == 0;
        const long file_end = ok ? ftell(glyph_info) : -1;
        ok = ok && file_end >= header_end && fseek(glyph_info, header_end, SEEK_SET) == 0 &&
            static_cast<uint64_t>(gi.num_glyphs_) * sizeof(gosGlyphMetrics) <= static_cast<uint64_t>(file_end - header_end);
    }
    if (!ok) {
        SPEW(("%s: bad glyph file\n", glyphFile));
        gi.num_glyphs_ = 0;
        fclose(glyph_info);
        return false;
    }

    size_t num_structs_read = 0;

    gi.glyphs_ = new gosGlyphMetrics[gi.num_glyphs_];

    while(num_structs_read!= gi.num_glyphs_) {
        const size_t n = fread(&gi.glyphs_[num_structs_read],
                sizeof(gosGlyphMetrics), 
                gi.num_glyphs_ - num_structs_read,
                glyph_info);
        if (n == 0) {
            SPEW(("%s: glyph table cut short\n", glyphFile));
            delete[] gi.glyphs_;
            gi.glyphs_ = NULL;
            gi.num_glyphs_ = 0;
            fclose(glyph_info);
            return false;
        }
        num_structs_read += n;
    }

    fclose(glyph_info);

    return true;
}


