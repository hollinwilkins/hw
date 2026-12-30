// Copyright (C) 2026 Hollin Wilkins
// SPDX-License-Identifier: Zlib

#ifndef SCRIPZ_H
#define SCRIPZ_H

/*

scripz.h v0.1.0 - text layout engine
by Hollin Wilkins

SECURITY
    This library provides no security guarantees whatsoever.

WHAT DOES THIS LIBRARY DO?
    Text layout is the process of figuring out how to place text on a screen. It
    is required for almost everything we do on computers in one form or another.
    Text layout can be a very complex task; think of all the ways you can layout
    and format text in a word processing application, including flowing it around
    images, including multiple languages, multiple fonts, embed right-to-left
    language inside of left-to-right language. This is how we communicate for the
    most part in the digital world, and so getting the layout of text right is
    crucial for applications. Web browsers, operating systems, text editors all
    have very advanced engines to do this.

FEATURES
    -   no hard C runtime requirements
    -   single static memory allocations provided by caller for api, fonts, and text objects
    -   font management: manage font families easily with OpenType fonts
    -   font fallbacks for mixed language support
    -   full unicode bidirectional algorithm implementation: https://unicode.org/reports/tr9/
    -   full shaping with kb_text_shape.h as the backend: ligatures, kerning, marks, all of the
        advanced features you want from a shaper
    -   styling: font size, weight, italicisation, underlines, strikethroughs
    -   mixed font sizes
    -   flow: manages left-to-right (LTR) and right-to-left (RTL) text
    -   float boxex: flows text around rectangles
    -   fast reflow based on width of container, no expensive reshaping
    -   text alignment to left, right, margin left, margin right and center
    -   codepoint-level metadata to support carets, text selection, and text editor backends
    -   grapheme-aware which makes it even better for the above use cases
    -   render using a simple iterator over lines, segments, and glyphs
    -   FUTURE: vertical text layouts, variable font support, colr fonts
    -   NON-FEATURE: rendering will always be left to the caller, see scriblz.h for a
        capable rendering backend

API
    There are 4 main objects that drive the API:
        1.  scripz_api              - context for driving all of the scripz API
        2.  scripz_fonts            - font library and management
        3.  scripz_text             - contains all of the information to layout user's rich text
        4.  scripz_display_iter     - iterator for display elements: lines, segments and glyphs

    The general usage flow is:
        1.  create scripz_api and scripz_fonts
        2.  load all of your fonts into scripz_fonts
        3.  build scripz_text objects for text you want to display
        4.  run text flow on your scripz_text objects with the desired width, line-height,
            and letter spacing
        5.  iterate over the display elements using a scripz_display_iter to render them

    Memory management
        Memory is managed entirely by the user. Functions that require an allocated buffer
        will always have an output parameter to specify the required size of the buffer.
        You can "dry-run" these functions with NULL buffers to get sizing requirements.

        This library also integrates with hw_mems.h allocator. Functions that require
        memory allocations will have a `*_alloc` version that takes in a mems_allocator
        instead of an allocated buffer. These are provided for convenience.

    Error handling
        The API uses a sticky error pattern. Errors are sticky to the scripz_text objects,
        so if building fails, so will text flow and iteration. Every API function that
        can error will return a scripz_result.
            -   scripz_ok       -   indicates successful operation
            -   scripz_error    -   indicates an error occurred
            -   scripz_alloc    -   indicates this operation will succeed
                                    if retried with a larger buffer

    Scopes
        A stack of scopes manages the current state of available fonts, weight, italics,
        size, underlines, strikethroughs, language, text direction, and other text layout
        state. This allows users to cleanly push and pop these attributes while building text.

API DOCUMENTATION

    THE FONTS API

        scripz_result scripz_fonts_init(
            scripz_fonts ** fonts,                  // pointer to the fonts library
            const scripz_fonts_options * options,   // options for capacity and max fonts
            scripz_size buffer_len,                 // size in bytes of buffer, pass 0 for "dry-run"
            void * buffer,                          // buffer sized with `buffer_len` bytes,
                                                    // SCRIPZ_NULL for "dry-run"
            scripz_size * required_size             // required `buffer_len` based on options
        )
            Initializes and places the fonts library. Can be used to size the buffer.
            Return scripz_alloc if the buffer is too small. Use `required_size` to allocate
            a buffer that is large enough.

        scripz_result scripz_fonts_init_alloc(
            scripz_fonts ** fonts,                  // pointer to the fonts library
            const scripz_fonts_options * options,   // options for capacity and max fonts
            const mems_allocator * allocator        // used to allocate memory
        )
            Initializes and places the fonts library. Uses `allocator` to allocate memory.
            See scripz_fonts_init.

        void scripz_fonts_deinit_alloc(
            scripz_fonts * fonts,               // fonts library
            const mems_allocator * allocator    // memory allocator
        )
            Frees all memory for the fonts library.

        scripz_result scripz_fonts_add_font(
            scripz_fonts * fonts,   // the fonts library
            const char * ttf,       // ttf/otf bytes
            scripz_size ttf_len     // length of ttf buffer
        )
            Adds all of the font faces in `ttf`. Indexes by family name, weight, italics.

        scripz_result scripz_fonts_add_font_file(
            scripz_fonts * fonts,       // fonts library
            const char * file_path,     // path to the ttf/otf file
            scripz_size buffer_len,     // size of `buffer` in bytes, 0 for "dry-run"
            void * buffer,              // buffer to store file contents, SCRIPZ_NULL for "dry-run"
            scripz_size * required_size // required `buffer_len` to succeed
        )
            Adds all of the font faces contained by the font at `file_path`.
            Not available if SCRIPZ_NO_CRT is defined.

        scripz_result scripz_fonts_add_font_file_alloc(
            scripz_fonts * fonts,               // fonts library
            const char * file_path,             // path to the ttf/otf file
            const mems_allocator * allocator    // used to allocated temporary buffer to read file
        )
            See scripz_fonts_add_font_file.
            Not available if SCRIPZ_NO_CRT is defined.

        scripz_result scripz_fonts_set_default_family(
            scripz_fonts * fonts,       // fonts library
            const char * name           // name of default font family
        )
            Sets the default font family, which gets used during build if no font family is set.

        scripz_result scripz_fonts_get_font_ttf(
            const scripz_fonts * fonts,     // fonts library
            scripz_u32 font_id,             // font_id (from scripz_display_segment)
            void ** ttf,                    // ttf content
            scripz_size * ttf_len           // length of `ttf` in bytes
        )
            Gets the backing TTF data for a given font. Useful if you want to do your own processing on a glyph.

        scripz_result scripz_fonts_get_font_otf(
            const scripz_fonts * fonts,     // fonts library
            scripz_u32 font_id,             // font_id (from scripz_display_segment)
            hwotf_font ** font              // hw_otf.h font: outlines, boxes, axes
        )
            Useful for when you are going to display a glyph: outline it with hwotf_glyph_outline and the
            segment's coords (scripz_display_segment.coords, F2DOT14, divide by 16384).

    THE BUILDER API

        scripz_result scripz_api_init(
            scripz_api ** api,                  // builder api
            const scripz_options * options,     // builder options (memory sizing)
            scripz_fonts * fonts,               // fonts library (its instance ids change)
            scripz_size buffer_len,             // length of `buffer` in bytes, 0 for "dry-run"
            void * buffer,                      // allocated buffer, SCRIPZ_NULL for "dry-run"
            scripz_size * required_size         // required `buffer_len` for the builder
        )
            Places and initializes a builder API.
            Returns scripz_alloc if buffer is not large enough. Use `required_size` to allocate a properly-sized
            buffer.

        scripz_result scripz_api_init_alloc(
            scripz_api ** api,                      // builder api
            const scripz_options * options,         // builder options
            scripz_fonts * fonts,                   // fonts library (its instance ids change)
            const mems_allocator * allocator        // memory allocator
        )
            Places and initializes a builder API.
            Uses `allocator` to allocate memory.

        void scripz_api_deinit_alloc(
            scripz_api * api,                       // builder api
            const mems_allocator * allocator        // memory allocator
        )
            See scripz_api_init.

        scripz_result scripz_begin(
            scripz_api * api,           // builder api
            scripz_text * text          // text buffer to build
        )
            Begins building a text object. End building using `scripz_end`.

        scripz_result scripz_end(
            scripz_api * api        // builder api
        )
            End building a text object.

        scripz_result scripz_push_scope(
            scripz_api * api        // builder api
        )
            Push a scope onto the scope stack.
            Scopes isolate the following settings:
                -   size                -   text size in pixels
                -   line_height         -   line height in pixels
                -   letter_spacing_x    -   additional letter spacing on x-axis
                -   pixel_grid          -   pixel fonts on their grid on/off, and their unit
                -   weight              -   text weight
                -   italic              -   italics on/off
                -   underline           -   underline on/off
                -   strike              -   strikethrough on/off
                -   language            -   language (four byte OpenType language name, e.g. ['A', 'R', 'A', ' '] = arabic)
                -   direction           -   left-to-right, right-to-left or auto
                -   families            -   font families for fallback
                -   features            -   shaping feature settings

        scripz_result scripz_pop_scope(
            scripz_api * api
        )
            Pop a scope off the scope stack. Restores all settings to the previous scope.

        scripz_result scripz_set_family(
            scripz_api * api,       // builder api
            const char * name       // list of family names, separated by `;`, decreasing priority
        )
            Sets the font family fallback chain. Can mix fonts for different scripts here to support
            mixed script text.

        scripz_result scripz_set_size(
            scripz_api * api,       // builder api
            float size              // font size in pixels
        )
            Sets the font size in pixels.

        scripz_result scripz_set_line_height(
            scripz_api * api,       // builder api
            float line_height       // line-height in pixels
        )
            Sets the line height in pixels.

        scripz_result scripz_set_letter_spacing_x(
            scripz_api * api,       // builder api
            float letter_spacing_x  // x letter spacing in pixels
        )
            Sets the letter spacing on the x-axis in pixels.

        scripz_result scripz_set_pixel_grid(
            scripz_api * api,       // builder api
            scripz_bool enabled     // pixel grid on/off
        )
            Pixel fonts on their grid: a font with a native pixel size (its smallest strike's,
            or its em over its grid's unit: hwotf_pixel_unit) is set at the largest whole
            multiple of it the size holds (at least 1x), and its metrics, advances, kerning,
            letter spacing and line height are whole pixels at its native size times that
            multiple, so 3x is exactly 3 times 1x. Other fonts' are whole pixels. A run on
            the grid has scripz_run_flag_pixel_grid and its multiple (pixel_scale, 0 for a
            font without a native size); its lines start on whole pixels.

        scripz_result scripz_set_pixel_unit(
            scripz_api * api,       // builder api
            float unit              // font units a pixel, 0: detected
        )
            The grid's unit for outline pixel fonts whose grid isn't detected.

        scripz_result scripz_set_weight(
            scripz_api * api,       // builder api
            scripz_u32 weight       // font weight
        )
            Sets the font weight.

        scripz_result scripz_set_italic(
            scripz_api * api,       // builder api
            scripz_bool enabled     // italics on/off
        )
            Sets italics on/off.

        scripz_result scripz_set_underline(
            scripz_api * api,       // builder api
            scripz_bool enabled     // underline on/off
        )
            Sets underline on/off.

        scripz_result scripz_set_strike(
            scripz_api * api,       // builder api
            scripz_bool enabled     // strikethrough on/off
        )
            Sets strikethrough on/off.

        scripz_result scripz_set_feature(
            scripz_api * api,           // builder api
            scripz_feature feature,     // shaping feature
            scripz_u16 value            // value of shaping feature, usually 0 or 1, but some
                                        // features are n
        )
            Configures a shaping feature.

        scripz_result scripz_set_language(
            scripz_api * api,           // builder api
            scripz_language language    // base language
        )
            Sets the base language for text.
            This is a paragraph-level setting, so this setting only changes on paragraph `\n` flush.
            This setting applies at the time a paragraph is opened with `scripz_write`.

        scripz_result scripz_set_direction(
            scripz_api * api,               // builder api
            scripz_direction direction      // base direction of text (LTR, RTL, auto)
        )
            Sets the base direction of text.
            This is a paragraph-level setting, so this setting only changes on paragraph `\n` flush.
            This setting applies at the time a paragraph is opened with `scripz_write`.

        scripz_result scripz_set_variation(
            scripz_api * api,       // builder api
            scripz_u32 tag,         // axis tag, e.g. SCRIPZ_TAG('w', 'd', 't', 'h')
            float value             // in the axis' user units
        )
            Sets a variable font axis (up to SCRIPZ_MAX_VARIATIONS per scope). Without one, a variable
            font's wght follows the weight, opsz the size and ital (or slnt) the italic style.
            Fonts without the axis ignore it. Only a font's first SCRIPZ_MAX_AXES axes vary.

        scripz_result scripz_set_tag(
            scripz_api * api,       // builder api
            scripz_u32 tag          // caller-owned tag
        )
            Allows caller to associate tag with text segments.
            Threaded through to scripz_display_segment output.

        scripz_result scripz_write(
            scripz_api * api,       // builder api
            const char * utf8       // utf8 text
        )
            Append text with all of the current settings to the text object.

        scripz_result scripz_write_n(
            scripz_api * api,       // builder api
            const char * utf8,      // utf8 text
            scripz_size utf8_len    // length of `utf8` in bytes
        )
            See `scripz_write`.

    THE TEXT API

        scripz_result scripz_text_init(
            scripz_text ** text,            // text buffer
            scripz_size capacity,           // capacity in bytes of the text buffer
            scripz_size buffer_len,         // length of `buffer` in bytes
            void * buffer,                  // memory buffer
            scripz_size * required_size     // required size of `buffer` in bytes
        )
            Places and allocates a text buffer.
            Text buffers are used to store a lot of data required to display it:

            SHAPING DATA (calculated during build and finalized at `scripz_end`)
                -   paragraphs      -   `\n` delimits paragraphs
                    -   utf8        -   source utf8 of the paragraph
                    -   codepoints  -   unicode codepoints
                    -   indices     -   utf8 source index of codepoints
                    -   levels      -   bidi level of codepoints
                    -   breaks      -   break flags of codepoints
                -   runs            -   glyph runs (all text settings required to
                                        display glyphs in the run)
                -   glyphs          -   individual glyphs

            FLOW DATA (calculated during `scripz_flow`)
                -   lines           -   breaks text at soft line breaks based on
                                        width and at paragraphs

        scripz_result scripz_text_init_alloc(
            scripz_text ** text,                    // builder api
            scripz_size capacity,                   // capacity in bytes of the text buffer
            const mems_allocator * allocator        // memory allocator
        )
            Places and allocates a text buffer. Allocated memory with `allocator`.
            See scripz_text_init.

        void scripz_text_deinit_alloc(
            scripz_text * text,                 // builder api
            const mems_allocator * allocator    // memory allocator
        )
            Frees memory of the text buffer.

        void scripz_text_reset(
            scripz_text * text      // text buffer
        )
            Clears all text data in the buffer, including shaping and flow data.

        void * scripz_text_get_userdata(
            const scripz_text * text        // text buffer
        )
            Returns the userdata set for this text buffer. See `scripz_text_set_userdata`.

        void * scripz_text_set_userdata(
            const scripz_text * text,       // text buffer
            void * userdata                 // user data
        )
            Sets userdata for this text. Useful for associating a bundle of styles/colors to text.
            Then use `scripz_set_tag` to set the id for text segments.
            The renderer can then use this information to style text appropriately.

        scripz_result scripz_text_flow(
            scripz_text * text,                 // text buffer
            float width                         // width of text container
        )
            Reflows the text buffer. Applies soft and hard line breaks.
            Determines line heights. Determines width/height of text container.
            If width is <= 0.0f, then the widest line is set as the width of the container.
            If width is > 0.0f, then the container width is set to width.
            Return scripz_alloc if text needs more space.

        scripz_result scripz_text_flow2(
            scripz_text * text,                     // text buffer
            float width,                            // width of text container
            const scripz_flow_options * options     // additional flow options
        )
            Use this if you need to reflow text around float boxes. Flow options
            allows you to specify rectangles that text needs flow around.

            Options:
                -   rects_len   -   number of rectangle to flow text around
                -   rects       -   rectangle geometries to flow text around

        scripz_result scripz_text_measure(
            const scripz_text * text,           // text buffer
            float * width,                      // width of flowed text
            float * height                      // height of flowed text
        )
            Measures a piece of text. Must be called AFTER `scripz_text_flow`.

        scripz_size scripz_text_get_paragraphs_len(
            const scripz_text * text        // text buffer
        )
            Number of paragraphs in text.

        const scripz_paragraph * scripz_text_get_paragraph(
            const scripz_text * text,       // text buffer
            scripz_size index               // paragraph index
        )
            Gets paragraph in text.

        const scripz_line * scripz_text_get_line(
            const scripz_text * text,       // text buffer
            scripz_size index               // line index
        )
            Gets line in text. Must be called after `scripz_flow`.

        scripz_size scripz_paragraph_get_utf8_len(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Returns number of UTF-8 bytes in the paragraph.

        scripz_size scripz_paragraph_get_codepoints_len(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Returns number of unicode codepoints in the paragraph.

        const scripz_u8 * scripz_paragraph_get_utf8(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Source UTF-8 bytes of the paragraph.

        const scripz_i32 * scripz_paragraph_get_codepoints(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Unicode codepoints.

        const scripz_u32 * scripz_paragraph_get_indices(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Index map of codepoint -> utf-8 source byte. Paragraph local.

        const scripz_u8 * scripz_paragraph_get_levels(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Unicode BIDI level for each codepoint.
            Useful for carets and selecting text.

        const scripz_break_flag * scripz_paragraph_get_breaks(
            const scripz_paragraph * paragraph      // paragraph of text
        )
            Break flags for each codepoint.
            Useful for breaking on word and grapheme boundaries.

    THE DISPLAY API

        scripz_result scripz_display_iter_init(
            scripz_display_iter ** iter,            // display iterator
            scripz_size buffer_len,                 // size in bytes of `buffer`, use 0 for "dry-run"
            void * buffer,                          // memory buffer, use SCRIPZ_NULL for "dry-run"
            scripz_size * required_size             // required size in bytes of `buffer`
        )
            Places and initializes a display iterator.
            Returns scripz_alloc if `buffer_len` is too small. Use `required_size` to allocate a buffer.

        scripz_result scripz_display_iter_init_alloc(
            scripz_display_iter ** iter,            // display iterator
            const mems_allocator * allocator        // memory allocator
        )
            Places and initializes a display iterator. Uses `allocator` to allocate memory.
            Return scripz_alloc if allocator could not allocate enough memory.

        void scripz_display_iter_deinit_alloc(
            scripz_display_iter * iter,             // display iterator
            const mems_allocator * allocator        // memory allocator
        )
            Frees memory allocated using `scripz_display_iter_init_alloc`.

        scripz_result scripz_display_iter_begin(
            scripz_display_iter * iter,             // display iterator
            const scripz_text * text,               // text to display
            scripz_align align                      // text alignment
        )
            Begins iterating a text buffer for display.
            Align determines how to align the text within the text container.
            A text in error (its last build or flow failed, as one out of
            room) returns its error and displays nothing.

        scripz_bool scripz_display_iter_next(
            scripz_display_iter * iter,             // display iterator
            scripz_display * display                // display element
        )
            Iterates through display elements. Returns scripz_false when there are no more elements.
            Elements form a hierarchy from line -> segment -> glyph.
                Line: a display line
                    -   id              -   monotonically increasing id (can be used with scripz_text_get_line)
                    -   paragraph_id    -   id of paragraph this line belongs to (can be used with scripz_text_get_paragraph)
                    -   y               -   baseline y offset (used for underline/strikethrough)
                    -   leading         -   leading whitespace (used to properly center/align text)
                    -   trailing        -   trailing whitespace (used to properly center/align text)

                Segment: segment of a line with a shared font, size, and flags
                    -   id              -   monotonically increasing id
                    -   font_id         -   font_id (scripz_fonts_get_font_otf outlines its glyphs)
                    -   coords          -   variable font coordinates to outline with (NULL: default)
                    -   flags           -   underline, strikethrough, and italics flags
                    -   scale           -   scaling factor (used when outlining)
                    -   x               -   first x position of this segment (used to calculate
                                            strikethrough/underline spans)
                    -   strike_y        -   y offset from line baseline
                    -   strike_size     -   size in pixels of the strikethrough line
                    -   underline_y     -   y offset from baseline
                    -   underline_size  -   size in pixels of the underline

                Glyph: a single glyph in a segment to display
                    -   id              -   glyph id used for outlining with hw_otf.h
                    -   cluster         -   codepoint index (paragraph local), used to get break flags
                                            and levels (see paragraph functions)
                    -   x               -   absolute position of glyph within the text block
                    -   y               -   absolute position of glyph within the text block
                    -   offset_x        -   x + offset_x = draw position of glyph
                    -   offset_y        -   y + offset_y = draw position of glyph
                    -   advance_x       -   x advance of glyph (useful for selection highlights)
                    -   advance_y       -   y advance of glyph (useful for selection highlights)

COMPILING & LINKING
    This library requires C99 or later to compile.

    This library depends on several other C libraries and files found in this repository.

    The dependencies are contained in this project and are also structured as single C
    header files. Read the documentation in the dependent libraries for compiling/linking
    instructions.

    In one C/C++ file that includes this file, do this:
        #define SCRIPZ_IMPLEMENTATION
    before the include, that will create the implementation in that file.

    If you also do this:
        #define SCRIPZ_STATIC
    then all of the functions will be declared as static.

    If you do this:
        #define SCRIPZ_NO_CRT
    then we do not use the C standard library.
    In that case, if you want the system allocator implementation,
    you will need to provide your own defines for:
        SCRIPZ_LOG_ERROR
            defaults to fprintf otherwise
        SCRIPZ_SPRINTF
            defaults to sprintf otherwise
        SCRIPZ_STRLEN
            defaults to strlen otherwise
        SCRIPZ_STRNCMP
            defaults to strncmp otherwise
        SCRIPZ_STRNCPY
            defaults to strncpy otherwise
        SCRIPZ_MEMCPY
            defaults to memcpy otherwise
        SCRIPZ_MEMSET
            defaults to memset otherwise, and to a byte loop without the CRT
        SCRIPZ_MEMCMP
            defaults to memcmp otherwise
        SCRIPZ_QSORT
            defaults to qsort otherwise
        SCRIPZ_ABORT
            defaults to abort otherwise

EXAMPLES
    scripz_api * sz;
    scripz_fonts * fonts;
    scripz_text * text;
    scripz_display_iter * display_iter;

    SCRIPZ_ENSURE(scripz_fonts_init_alloc(
        &fonts,
        SCRIPZ_NULL,
        &mems_system_allocator
    ) == scripz_ok);

    SCRIPZ_ENSURE(scripz_api_init_alloc(
        &sz,
        SCRIPZ_NULL,
        fonts,
        &mems_system_allocator
    ) == scripz_ok);

    SCRIPZ_ENSURE(scripz_text_init_alloc(
        &text,
        1024 * 1024, // 1mb for text buffer
        &mems_system_allocator
    ) == scripz_ok);

    SCRIPZ_ENSURE(scripz_display_iter_init_alloc(
        &display_iter,
        &mems_system_allocator
    ) == scripz_ok);

    SCRIPZ_ENSURE(scripz_fonts_add_font_file_alloc(
        fonts,
        "my_font.ttf", // contains "My Font" family
        &mems_system_allocator
    ) == scripz_ok);

    // begin building/shaping text
    scripz_begin(sz, text);
        scripz_set_family(sz, "My Font; My Fallback Font")
        scripz_set_size(sz, 24.0f);
        scripz_write(sz, "Hello, world!\n");
    SCRIPZ_ENSURE(scripz_end(sz) == scripz_ok); // check for error here at least

    // flow the text to your desired width
    // NOTE:    you can reflow as much as you want after shaping, this is a relatively inexpensive operation
    //          reflow whenever width needs to changel
    //          Avoid reshaping (scripz_begin/end) when possible and opt for simply reflowing
    //          unless the text/styling changes
    SCRIPZ_ENSURE(scripz_text_flow(text, 256.0f) == scripz_ok);

    // iterate through display elements to render the text
    SCRIPZ_ENSURE(scripz_display_iter_begin(
        display_iter,
        text,
        scripz_align_margin_left
    ) == scripz_ok);

    scripz_display display;
    while (scripz_display_iter_next(display_iter, &display))
    {
        switch (display.kind)
        {
            case scripz_display_kind_line: break; // a line of text
            case scripz_display_kind_segment: break; // segment of text in a line
            case scripz_display_kind_glyph:
                // glyph attributes
                MyGlyphRenderer(&display.data.glyph);
        }
    }

 */

#ifndef SCRIPZ_NO_CRT
#   include <stddef.h>
#   include <stdint.h>
#   include <stdbool.h>
#   include <string.h>
#   include <stdio.h>
#endif

#ifndef SCRIPZ_NO_CRT
#   ifndef scripz_size
#       define scripz_size size_t
#   endif
#   ifndef scripz_ptr
#       define scripz_ptr uintptr_t
#   endif
#   ifndef scripz_u8
#       define scripz_u8 uint8_t
#   endif
#   ifndef scripz_u16
#       define scripz_u16 uint16_t
#   endif
#   ifndef scripz_u32
#       define scripz_u32 uint32_t
#   endif
#   ifndef scripz_u64
#       define scripz_u64 uint64_t
#   endif
#   ifndef scripz_i8
#       define scripz_i8 int8_t
#   endif
#   ifndef scripz_i16
#       define scripz_i16 int16_t
#   endif
#   ifndef scripz_i32
#       define scripz_i32 int32_t
#   endif
#   ifndef scripz_i64
#       define scripz_i64 int64_t
#   endif
#   ifndef scripz_bool
#       define scripz_bool bool
#   endif
#   ifndef scripz_true
#       define scripz_true true
#   endif
#   ifndef scripz_false
#       define scripz_false false
#   endif
#   ifndef SCRIPZ_NULL
#       define SCRIPZ_NULL NULL
#   endif
#else
#   ifndef scripz_size
#      if defined(__SIZE_TYPE__)
#          define scripz_size __SIZE_TYPE__
#      elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
       defined(__LP64__) || defined(_LP64) || (defined(__WORDSIZE) && __WORDSIZE == 64)
#          define scripz_size unsigned long long
#      elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
       defined(__ILP32__) || (defined(__WORDSIZE) && __WORDSIZE == 32)
#          define scripz_size unsigned int
#      else
#          define scripz_size unsigned long
#      endif
#   endif
#   ifndef scripz_ptr
#       if defined(__UINTPTR_TYPE__)
#           define scripz_ptr __UINTPTR_TYPE__
#       elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || \
        defined(__LP64__) || defined(_LP64) || defined(_WIND64)
#           define scripz_ptr unsigned long long
#       elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || \
        defined(__ILP32__) || defined(_WIN32)
#           define scripz_ptr unsigned int
#       else
#           define scripz_ptr unsigned long
#       endif
#   endif
#   ifndef scripz_u8
#      define scripz_u8 unsigned char
#   endif
#   ifndef scripz_u16
#       define scripz_u16 unsigned short
#   endif
#   ifndef scripz_u32
#      define scripz_u32 unsigned
#   endif
#   ifndef scripz_u64
#      define scripz_u64 unsigned long long
#   endif
#   ifndef scripz_i8
#      define scripz_i8 char
#   endif
#   ifndef scripz_i16
#       define scripz_i16 short
#   endif
#   ifndef scripz_i32
#      define scripz_i32 int
#   endif
#   ifndef scripz_i64
#      define scripz_i64 long long
#   endif
#   ifndef scripz_bool
#       define scripz_bool int
#   endif
#   ifndef scripz_true
#       define scripz_true 1
#   endif
#   ifndef scripz_false
#       define scripz_false 0
#   endif
#   ifndef SCRIPZ_NULL
#      define SCRIPZ_NULL 0
#   endif
#endif

#ifndef SCRIPZ_EXPORT
#   ifdef SCRIPZ_STATIC
#       define SCRIPZ_EXPORT static
#   else
#       ifdef __cplusplus
#           define SCRIPZ_EXPORT extern "C"
#       else
#           define SCRIPZ_EXPORT extern
#       endif
#   endif
#endif

#ifdef _MSC_VER
#   define SCRIPZ_INLINE static __forceinline
#   define SCRIPZ_NOINLINE static __declspec(noinline)
#   define SCRIPZ_ALIGNOF __alignof
#else
#   ifdef __has_attribute
#       if __has_attribute(always_inline)
#           define SCRIPZ_INLINE static inline __attribute__((always_inline))
#       endif
#       if __has_attribute(noinline)
#           define SCRIPZ_NOINLINE static __attribute__((noinline))
#       endif
#   endif
#   define SCRIPZ_ALIGNOF __alignof__
#endif

#ifndef SCRIPZ_INLINE
#   define SCRIPZ_INLINE static inline
#endif

#ifndef SCRIPZ_NOINLINE
#   define SCRIPZ_NOINLINE static
#endif

#ifndef SCRIPZ_NO_CRT
#   ifndef SCRIPZ_LOG_ERROR
#       define SCRIPZ_LOG_ERROR(...) fprintf(stderr, __VA_ARGS__)
#   endif
#   ifndef SCRIPZ_SPRINTF
#       define SCRIPZ_SPRINTF(...) sprintf(__VA_ARGS__)
#   endif
#   ifndef SCRIPZ_STRLEN
#       define SCRIPZ_STRLEN(string) strlen(string)
#   endif
#   ifndef SCRIPZ_STRNCMP
#       define SCRIPZ_STRNCMP(a, b, n) strncmp(a, b, n)
#   endif
#   ifndef SCRIPZ_STRNCPY
#       define SCRIPZ_STRNCPY(dst, src, n) strncpy(dst, src, n)
#   endif
#   ifndef SCRIPZ_MEMCPY
#       define SCRIPZ_MEMCPY(dst, src, n) memcpy(dst, src, n)
#   endif
#   ifndef SCRIPZ_MEMCMP
#       define SCRIPZ_MEMCMP(a, b, n) memcmp(a, b, n)
#   endif
#   ifndef SCRIPZ_MEMSET
#       define SCRIPZ_MEMSET(dst, value, n) memset(dst, value, n)
#   endif
#   ifndef SCRIPZ_QSORT
#       define SCRIPZ_QSORT(base, nel, width, compare) qsort(base, nel, width, compare)
#   endif
#   ifndef SCRIPZ_ABORT
#       define SCRIPZ_ABORT() abort()
#   endif
#   ifndef SCRIPZ_ASSERT
#       if defined(SCRIPZ_NO_ASSERT) || defined(NDEBUG)
#           define SCRIPZ_ASSERT(condition) ((void)(condition))
#       else
#           define SCRIPZ_ASSERT(condition) do { \
    if (!(condition)) { \
        SCRIPZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        SCRIPZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#else
#   ifndef SCRIPZ_MEMSET
SCRIPZ_INLINE void * scripz__memset(void * const dst, const int value, const scripz_size n)
{
    scripz_u8 * const bytes = (scripz_u8 *)dst;
    for (scripz_size i = 0; i < n; i++) bytes[i] = (scripz_u8)value;
    return dst;
}
#       define SCRIPZ_MEMSET(dst, value, n) scripz__memset(dst, value, n)
#   endif
#   ifndef SCRIPZ_ASSERT
#       if defined(SCRIPZ_NO_ASSERT) || defined(NDEBUG)
#           define SCRIPZ_ASSERT(condition) ((void)(condition))
#       else
#           define SCRIPZ_ASSERT(condition) do { \
    if (!(condition)) { \
        SCRIPZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n\n", \
                #condition, __FILE__, __LINE__); \
        SCRIPZ_ABORT(); \
    } \
} while (0)
#       endif
#   endif
#endif

#ifndef SCRIPZ_PANIC
#   define SCRIPZ_PANIC(...) do { \
    SCRIPZ_LOG_ERROR(__VA_ARGS__); \
    abort(); \
} while(0)
#endif

#ifndef SCRIPZ_ENSURE
#   define SCRIPZ_ENSURE(condition) do { \
    if (!(condition)) { \
        SCRIPZ_LOG_ERROR("Assertion failed: %s, file %s:%d\n", \
                #condition, __FILE__, __LINE__); \
        SCRIPZ_ABORT(); \
    } \
} while (0)
#endif

#ifndef SCRIPZ_TRY
#   define SCRIPZ_TRY(expr) do { \
    const scripz_result __try_result = (expr); \
    if (__try_result != scripz_ok) return __try_result; \
} while (0)
#endif

#ifndef SCRIPZ_MIN
#   define SCRIPZ_MIN(a, b) ((a) < (b) ? a : b)
#endif

#ifndef SCRIPZ_MAX
#   define SCRIPZ_MAX(a, b) ((a) > (b) ? a : b)
#endif


#include "hw_mems.h"
#include "kb_text_shape.h"
#include "hw_otf.h"
#include "hw_simd.h"

/*
SECURITY NOTICE

scripz.h handles lro and lre control characters, which have known security flaws.
If you are using scripz.h in your application, make sure to guard against them:

See:
https://www.unicode.org/reports/tr36/tr36-15.html
https://attack.mitre.org/techniques/T1036/002/
 */

#define SCRIPZ_LRE "\xE2\x80\xAA" // U+202A left-to-right embedding
#define SCRIPZ_RLE "\xE2\x80\xAB" // U+202B right-to-left embedding
#define SCRIPZ_LRO "\xE2\x80\xAD" // U+202D left-to-right override
#define SCRIPZ_RLO "\xE2\x80\xAE" // U+202E right-to-left override
#define SCRIPZ_PDF "\xE2\x80\xAC" // U+202C pop directional formatting (ends LRE/RLE/LRO/RLO)

#define SCRIPZ_LRI "\xE2\x81\xA6" // U+2066 left-to-right isolate
#define SCRIPZ_RLI "\xE2\x81\xA7" // U+2067 right-to-left isolate
#define SCRIPZ_FSI "\xE2\x81\xA8" // U+2068 first-strong isolate
#define SCRIPZ_PDI "\xE2\x81\xA9" // U+2069 pop directional isolate

#define SCRIPZ_NORMAL_FONT_WEIGHT 400

// variable font axes a run keeps coordinates for
#ifndef SCRIPZ_MAX_AXES
#   define SCRIPZ_MAX_AXES 16
#endif

// variations a scope can set
#ifndef SCRIPZ_MAX_VARIATIONS
#   define SCRIPZ_MAX_VARIATIONS 8
#endif

#define SCRIPZ_TAG(a, b, c, d) HWOTF_TAG(a, b, c, d)
#define SCRIPZ_UNBOUNDED_WIDTH (1e30f)
#define SCRIPZ_UNKNOWN_STRLEN ((scripz_size)-1)
#define SCRIPZ_UNKNOWN_FAMILY ((scripz_u32)-1)

typedef scripz_u32 scripz_result;
typedef enum scripz_result_enum
{
    // success
    scripz_ok = 1,

    // something went wrong
    scripz_error = 2,

    // allocate more memory and try again
    scripz_alloc = 3,
} scripz_result_enum;

typedef scripz_u32 scripz_direction;
typedef enum scripz_direction_enum
{
    // direction is not known
    scripz_direction_none = 0,

    // left-to-right
    scripz_direction_ltr = 1,

    // right-to-left
    scripz_direction_rtl = 2,
} scripz_direction_enum;

// feature to configure for shaper
typedef scripz_u16 scripz_feature;
typedef enum scripz_feature_enum
{
    // liga
    scripz_feature_standard_ligatures = 0,
    // clig
    scripz_feature_contextual_ligatures = 1,
    // dlig
    scripz_feature_discretionary_ligatures = 2,
    // hlig
    scripz_feature_historical_ligatures = 3,

    // kern
    scripz_feature_kerning = 4,
    // calt
    scripz_feature_contextual_alternates = 5,

    // smcp
    scripz_feature_small_caps = 6,
    // c2sc
    scripz_feature_caps_to_small_caps = 7,
    // pcap
    scripz_feature_petite_caps = 8,
    // c2pc
    scripz_feature_caps_to_petite_caps = 9,
    // case
    scripz_feature_case_sensitive_forms = 10,
    // titl
    scripz_feature_titling = 11,
    // unic
    scripz_feature_unicase = 12,

    // lnum
    scripz_feature_lining_figures = 13,
    // onum
    scripz_feature_oldstyle_figures = 14,
    // tnum
    scripz_feature_tabular_figures = 15,
    // pnum
    scripz_feature_proportional_figures = 16,
   // zero
    scripz_feature_slashed_zero = 17,
    // frac
    scripz_feature_fractions = 18,
    // afrc
    scripz_feature_alternative_fractions = 19,
    // sups
    scripz_feature_superscript = 20,
    // subs
    scripz_feature_subscript = 21,
    // sinf
    scripz_feature_scientific_inferiors = 22,
    // ordn
    scripz_feature_ordinals = 23,

    // hist
    scripz_feature_historical_forms = 24,

    // aalt
    scripz_feature_all_alternates = 25,
    // salt
    scripz_feature_stylistic_alternates = 26,
    // nalt
    scripz_feature_annotation_forms = 27,
    // ornm
    scripz_feature_ornaments = 28,
    // swsh
    scripz_feature_swash = 29,

    // ss01 - ss20
    scripz_feature_stylistic_set_1 = 101,
    scripz_feature_stylistic_set_20 = 120,

    // cv01 - cv99
    scripz_feature_character_variant_1 = 201,
    scripz_feature_character_variant_99 = 299,
} scripz_feature_enum;

// fourcc language (see kb_text_shape.h kbts_language enum)
typedef scripz_u32 scripz_language;

// flags for breaking text in different ways
// these are taken from kbts during break analysis
// these are flags on codepoints, not glyphs
typedef scripz_u8 scripz_break_flag;
typedef enum scripz_break_flag_enum
{
    // can soft break before this glyph
    scripz_break_flag_soft_break = 1u << 0,

    // must break before this glyph
    scripz_break_flag_hard_break = 1u << 1,

    // word boundary at this glyph
    // used for selecting words
    scripz_break_flag_word_break = 1u << 2,

    // grapheme boundary at this glyph
    // used to group glyphs by grapheme
    scripz_break_flag_grapheme_break = 1u << 3,

    // text direction is changing
    scripz_break_flag_direction_break = 1u << 4,

    // script is changing
    scripz_break_flag_script_break = 1u << 5,

    // this codepoint is whitespace
    scripz_break_flag_is_whitespace = 1u << 6,
} scripz_break_flags_enum;

// per-run flags
typedef scripz_u16 scripz_run_flag;
typedef enum scripz_run_flag_enum
{
    // underline enabled for this run or segment
    scripz_run_flag_underline = 1u << 0,

    // strikethrough enabled for this run or segment
    scripz_run_flag_strike = 1u << 1,

    // this segment is right-to-left
    scripz_run_flag_rtl = 1u << 2,

    // this run is on a pixel grid (scripz_set_pixel_grid): its metrics and
    // positions whole pixels
    scripz_run_flag_pixel_grid = 1u << 3,
} scripz_run_flag_enum;

// how to align text within a line box
typedef scripz_u32 scripz_align;
typedef enum scripz_align_enum
{
    // ink box is centered in available width of line box
    scripz_align_center = 0,

    // ink box is aligned to the left side of the line box
    scripz_align_left = 1,

    // ink box is aligned to left + LSB of first glyph
    scripz_align_margin_left = 2,

    // ink box is aligned to write of the line box
    scripz_align_right = 3,

    // ink box is aligned to right - RSB of the last glyph
    scripz_align_margin_right = 4,

    // the pen starts at the left side of the line box: its whitespace kept,
    // as typed (inputs, code)
    scripz_align_start = 5,
} scripz_align_enum;

// used to flow text around float boxes
typedef struct scripz_rect
{
    float x0, y0;
    float x1, y1;
} scripz_rect;

// defines additional options (aside from width)
// for text reflow. currently this is only floating boxes
typedef struct scripz_flow_options
{
    scripz_size rects_len;
    const scripz_rect * rects;
} scripz_flow_options;

// options for sizing buffers used by the Scripz API
typedef struct scripz_options
{
    // capacity in bytes of the buffer kb_text_shape.h uses
    // for shaping runs of text
    scripz_size shaping_capacity;

    // maximum number of bytes in a single '\n'-delimited paragraph
    scripz_size max_paragraph_bytes;

    // maximum number of style spans within a single paragraph
    scripz_size max_spans;

    // size in bytes of scratch buffer available for storing
    // span styling data (font families and features)
    // per paragraph
    scripz_size spans_capacity;

    // maximum number of scopes (scripz_push_scope/scripz_pop_scope) depth
    scripz_size max_scopes;

    // maximum number of font families that can style a single span
    scripz_size max_families;

    // maximum number of fonts that can be used for glyph fallbacks
    scripz_size max_font_fallbacks;

    // maximum number of shaping features that can be stored up to
    // the current scope depth
    scripz_size max_features;

    // default size of text
    float default_size;

    // true if this options has already been initialized
    scripz_bool is_initialized;
} scripz_options;

typedef struct scripz_api scripz_api;

// options for sizing buffers used by the fonts object
typedef struct scripz_fonts_options
{
    // maximum number of fonts that can be held by this library
    scripz_size max_fonts;

    // maximum number of different font families that can be held
    scripz_size max_families;

    // capacity for raw ttf bytes and kbts-parsed fonts
    scripz_size capacity;

    // capacity for family names
    scripz_size names_capacity;

    // maximum number of variable font instances (a font and its coordinates)
    // with ids at once, at most 65535; when full, the oldest's slot is reused
    scripz_size max_instances;

    // true if this options has already been initialized
    scripz_bool is_initialized;
} scripz_fonts_options;

typedef struct scripz_fonts scripz_fonts;
typedef struct scripz_text scripz_text;
typedef struct scripz_display_iter scripz_display_iter;

// a paragraph of text (delimited by '\n')
typedef struct scripz_paragraph
{
    // number of shaped runs in this paragraph
    scripz_u32 runs_len;

    // global cluster offset (used for getting glyph metadata)
    // glyphs store paragraph-relative cluster offsets
    scripz_u32 cluster;

    // length in bytes of this paragraph
    scripz_u32 utf8_len;

    // number of unicode codepoints in this paragraph
    scripz_u32 codepoints_len;

    // offset into the text buffer for codepoints data
    // this has `codepoints_len` elements
    scripz_u32 codepoints_index;

    // offset into the text buffer for index data
    // this has `codepoints_len` elements
    scripz_u32 indices_index;

    // offset into the text buffer for bidi levels data
    // this has `codepoints_len` elements
    scripz_u32 levels_index;

    // offset into the text buffer for break flags data
    scripz_u32 breaks_index;
    // this has `codepoints_len` elements

    // total length in bytes of this paragraph, including
    // all of its buffers
    scripz_u32 len;

    // paragraph strut (ascent + line_gap / 2)
    // used to ensure minimum height for lines
    float strut_over;

    // paragraph strut (descent + line_gap / 2)
    // used to ensure minimum height for lines
    float strut_under;

    // base bidi level of paragraph, only ever 0 (left-to-right) or 1 (right-to-left)
    scripz_u8 base_level;
} scripz_paragraph;

// a run of glyphs sharing the same attributes
typedef struct scripz_run
{
    // number of glyphs in this run
    scripz_u32 glyphs_len;

    // font id, use with scripz_fonts_get_font_* functions
    scripz_u32 font_id;

    // caller-specified tag (use for styling text with colors
    // or whatever you want to do with it)
    scripz_u32 tag;

    // font-size / units-per-em, used to scale design units to pixels
    float scale;

    // font ascent (scaled)
    float ascent;

    // font descent (scaled)
    // positive value (unlike raw ttf values)
    float descent;

    // (ascent + leading / 2)
    // leading = line_gap if no user-defined line-height
    // leading = (line-height - (ascent + descent)) if line-height is defined
    float over;

    // (descent + leading / 2)
    // leading = line_gap if no user-defined line-height
    // leading = (line-height - (ascent + descent)) if line-height is defined
    float under;

    // height of this run
    float height;

    // run flags (underline, strikethrough, right-to-left, pixel grid)
    scripz_run_flag flags;

    // bidi level of this run
    scripz_u8 level;

    // on a pixel grid: each of its font's pixels this many pixels (its size
    // its native size times it); 0 off the grid or for a font without one
    scripz_u32 pixel_scale;

    // variable font coordinates (normalized, F2DOT14) of the run's first axis_count axes;
    // axis_count is 0 for a font's default instance
    scripz_u32 axis_count;
    scripz_i16 coords[SCRIPZ_MAX_AXES];

    // the font instance (font and coords): 0 for the default, else its id in
    // the fonts (its slot + 1 | the slot's generation << 32); ids aren't
    // reused, so equal ids are the same font and coords
    // (as two words, low then high: runs sit in the text's buffer at a
    // u32's alignment)
    scripz_u32 instance_id[2];
} scripz_run;

// a shaped glyph
typedef struct scripz_glyph
{
    // run id this glyph belongs to
    scripz_u32 run_id;

    // x, y advance are how far the pen moves after drawing this glyph
    float advance_x, advance_y;

    // x, y offset are how far the pen moves before drawing this glyph
    float offset_x, offset_y;

    // id of this glyph, used to get outline data (hwotf_glyph_outline)
    scripz_u32 id;

    // paragraph-local codepoint index
    // used to get codepoint-level data for this glyph
    scripz_u32 cluster;
} scripz_glyph;

// flags for a line segment
typedef scripz_u32 scripz_segment_flag;
typedef enum scripz_segment_flag_enum
{
    // indicates this segment is the first segment in the line
    // height, over, under are all constant for all segments
    // in a line
    scripz_segment_flag_line = 1u << 0,

    // its first glyph's run is on a pixel grid: it starts on a whole pixel
    scripz_segment_flag_pixel_grid = 1u << 1,
} scripz_segment_flag_enum;

// a segment of text within a line
typedef struct scripz_segment
{
    // id, use with scripz_text_get_paragraph
    scripz_u32 paragraph_id;

    // index of last glyph in this segment
    scripz_u32 end_glyph;

    // flags for this segment (start-of-line)
    scripz_segment_flag flags;

    // start x position
    float x0;

    // end x position
    float x1;

    // y baseline
    float y;

    // width of advance content
    float width;

    // height of this segment
    float height;

    // leading whitespace
    float leading;

    // trailing whitespace
    float trailing;

    // left-side-bearing of first glyph
    float leading_margin;

    // right-side-bearing of last glyph
    float trailing_margin;

    // (ascent + leading / 2)
    // leading = line_gap if no user-defined line-height
    // leading = (line-height - (ascent + descent)) if line-height is defined
    float over;

    // (descent + leading / 2)
    // leading = line_gap if no user-defined line-height
    // leading = (line-height - (ascent + descent)) if line-height is defined
    float under;
} scripz_segment;

// a line of text to display
typedef struct scripz_display_line
{
    // id, can be used with scripz_text_get_segment
    // lines are not store, just segments, this is the
    // id of the first segment in the line
    scripz_u32 id;

    // id, can be used with scripz_text_get_paragraph
    scripz_u32 paragraph_id;

    // baseline y value
    float y;

    // leading whitespace
    // needed to properly align content
    float leading;

    // trailing whitespace
    // needed to properly align content
    float trailing;
} scripz_display_line;

// a segment of text within a line
typedef struct scripz_display_segment
{
    // id of this segment, use with scripz_text_get_segment
    scripz_u32 id;

    // font id, used for outlining glyphs (scripz_fonts_get_font_otf)
    scripz_u32 font_id;

    // the run's variable font coordinates (see scripz_run), NULL for the default instance
    const scripz_i16 * coords;
    scripz_u32 axis_count;

    // the run's font instance (scripz_run.instance_id): 0 for the default
    scripz_u64 instance_id;

    // user-defined tag associated with this segment of text
    scripz_u32 tag;

    // flags for this segment (underline, strikethrough, right-to-left)
    scripz_run_flag flags;

    // scales design units to pixels
    float scale;

    // the run's pixel_scale (see scripz_run): its font's pixels this many
    // pixels each, 0 off a pixel grid
    scripz_u32 pixel_scale;

    // starting x position of this segment
    float x;

    // y offset and size of strikethrough
    float strike_y, strike_size;

    // y offset and size of underline
    float underline_y, underline_size;
} scripz_display_segment;

typedef struct scripz_display_glyph
{
    // absolute pen position
    float x, y;

    // move pen this much before drawing glyph
    float offset_x, offset_y;

    // move pen from x, y by this much for next glyph location
    // not needed except for selecting text probably
    float advance_x, advance_y;

    // glyph id, used with hwotf_glyph_outline to outline the glyph
    scripz_u32 id;

    // paragraph-local codepoint index
    scripz_u32 cluster;
} scripz_display_glyph;

// kind of display element
typedef scripz_u32 scripz_display_kind;
typedef enum scripz_display_kind_enum
{
    // a line display element
    // pretty much just metadata for contained glyphs
    scripz_display_kind_line = 1,

    // a segment within a line
    // pretty much just metadata for contained glyphs
    scripz_display_kind_segment = 2,

    // an actual glyph to render
    scripz_display_kind_glyph = 3,
} scripz_display_kind_enum;

// data corresponding to display kind
typedef union scripz_display_data
{
    scripz_display_line line;
    scripz_display_segment segment;
    scripz_display_glyph glyph;
} scripz_display_data;

// a single display element when iterating
// through text to display
typedef struct scripz_display
{
    scripz_display_kind kind;
    scripz_display_data data;
} scripz_display;

SCRIPZ_EXPORT void scripz_options_init(scripz_options * options);

SCRIPZ_EXPORT scripz_result scripz_api_init(
    scripz_api ** api,
    const scripz_options * options,
    scripz_fonts * fonts,
    scripz_size buffer_len,
    void * buffer,
    scripz_size * required_size
);

SCRIPZ_EXPORT scripz_result scripz_api_init_alloc(
    scripz_api ** api,
    const scripz_options * options,
    scripz_fonts * fonts,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT void scripz_api_deinit_alloc(
    scripz_api * api,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT scripz_result scripz_begin(scripz_api * api, scripz_text * text);
SCRIPZ_EXPORT scripz_result scripz_end(scripz_api * api);

SCRIPZ_EXPORT scripz_result scripz_push_scope(scripz_api * api);
SCRIPZ_EXPORT scripz_result scripz_pop_scope(scripz_api * api);

SCRIPZ_EXPORT scripz_result scripz_set_family(scripz_api * api, const char * name);
SCRIPZ_EXPORT scripz_result scripz_set_size(scripz_api * api, float size);
SCRIPZ_EXPORT scripz_result scripz_set_line_height(scripz_api * api, float line_height);
SCRIPZ_EXPORT scripz_result scripz_set_letter_spacing_x(scripz_api * api, float letter_spacing_x);
SCRIPZ_EXPORT scripz_result scripz_set_pixel_grid(scripz_api * api, scripz_bool enabled);
SCRIPZ_EXPORT scripz_result scripz_set_pixel_unit(scripz_api * api, float unit);
SCRIPZ_EXPORT scripz_result scripz_set_weight(scripz_api * api, scripz_u32 weight);
SCRIPZ_EXPORT scripz_result scripz_set_italic(scripz_api * api, scripz_bool enabled);
SCRIPZ_EXPORT scripz_result scripz_set_underline(scripz_api * api, scripz_bool enabled);
SCRIPZ_EXPORT scripz_result scripz_set_strike(scripz_api * api, scripz_bool enabled);
SCRIPZ_EXPORT scripz_result scripz_set_feature(scripz_api * api, scripz_feature feature, scripz_u16 value);
SCRIPZ_EXPORT scripz_result scripz_set_language(scripz_api * api, scripz_language language);
SCRIPZ_EXPORT scripz_result scripz_set_direction(scripz_api * api, scripz_direction direction);
SCRIPZ_EXPORT scripz_result scripz_set_variation(scripz_api * api, scripz_u32 tag, float value);
SCRIPZ_EXPORT scripz_result scripz_set_tag(scripz_api * api, scripz_u32 tag);

SCRIPZ_EXPORT scripz_result scripz_write(scripz_api * api, const char * utf8);
SCRIPZ_EXPORT scripz_result scripz_write_n(scripz_api * api, const char * utf8, scripz_size utf8_len);

SCRIPZ_EXPORT void scripz_fonts_options_init(scripz_fonts_options * options);

SCRIPZ_EXPORT scripz_result scripz_fonts_init(
    scripz_fonts ** fonts,
    const scripz_fonts_options * options,
    scripz_size buffer_len,
    void * buffer,
    scripz_size * required_size
);

SCRIPZ_EXPORT scripz_result scripz_fonts_init_alloc(
    scripz_fonts ** fonts,
    const scripz_fonts_options * options,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT void scripz_fonts_deinit_alloc(
    scripz_fonts * fonts,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font(
    scripz_fonts * fonts,
    scripz_size ttf_len,
    const void * ttf
);
// the same under family (CSS's @font-face font-family: its faces that
// family's whatever their name tables say; NULL: theirs)
SCRIPZ_EXPORT scripz_result scripz_fonts_add_font_as(
    scripz_fonts * fonts,
    scripz_size ttf_len,
    const void * ttf,
    const char * family
);

#ifndef SCRIPZ_NO_CRT

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font_file(
    scripz_fonts * fonts,
    const char * file_path,
    scripz_size buffer_len,
    void * buffer,
    scripz_size * required_size
);

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font_file_alloc(
    scripz_fonts * fonts,
    const char * file_path,
    const mems_allocator * allocator
);

#endif

SCRIPZ_EXPORT scripz_result scripz_fonts_set_default_family(
    scripz_fonts * fonts,
    const char * name
);

SCRIPZ_EXPORT scripz_result scripz_fonts_get_font_ttf(
    const scripz_fonts * fonts,
    scripz_u32 font_id,
    void ** ttf,
    scripz_size * ttf_len
);

SCRIPZ_EXPORT scripz_result scripz_fonts_get_font_otf(
    const scripz_fonts * fonts,
    scripz_u32 font_id,
    hwotf_font ** font
);

SCRIPZ_EXPORT scripz_result scripz_fonts_get_font_kbts(
    const scripz_fonts * fonts,
    scripz_u32 font_id,
    kbts_font ** font
);

SCRIPZ_EXPORT scripz_result scripz_text_init(
    scripz_text ** text,
    scripz_size capacity,
    scripz_size buffer_len,
    void * buffer,
    scripz_size * required_size
);

SCRIPZ_EXPORT scripz_result scripz_text_init_alloc(
    scripz_text ** text,
    scripz_size capacity,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT void scripz_text_deinit_alloc(
    scripz_text * text,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT void scripz_text_reset(scripz_text * text);

SCRIPZ_EXPORT void * scripz_text_get_userdata(scripz_text * text);
SCRIPZ_EXPORT void scripz_text_set_userdata(scripz_text * text, void * userdata);

SCRIPZ_EXPORT scripz_result scripz_text_flow(
    scripz_text * text,
    float width
);

SCRIPZ_EXPORT scripz_result scripz_text_flow2(
    scripz_text * text,
    float width,
    const scripz_flow_options * options
);

SCRIPZ_EXPORT scripz_result scripz_text_measure(
    const scripz_text * text,
    float * width, float * height
);

SCRIPZ_EXPORT scripz_size scripz_text_get_paragraphs_len(const scripz_text * text);
SCRIPZ_EXPORT const scripz_paragraph * scripz_text_get_paragraph(const scripz_text * text,scripz_size index);
SCRIPZ_EXPORT const scripz_run * scripz_text_get_run(const scripz_text * text, scripz_size index);

SCRIPZ_EXPORT const scripz_segment * scripz_text_get_line(
    const scripz_text * text,
    scripz_size index
);

SCRIPZ_EXPORT const scripz_segment * scripz_text_get_segment(
    const scripz_text * text,
    scripz_size index
);

SCRIPZ_EXPORT scripz_size scripz_paragraph_get_utf8_len(const scripz_paragraph * paragraph);
SCRIPZ_EXPORT scripz_size scripz_paragraph_get_codepoints_len(const scripz_paragraph * paragraph);
SCRIPZ_EXPORT const scripz_u8 * scripz_paragraph_get_utf8(const scripz_paragraph * paragraph);
SCRIPZ_EXPORT const scripz_i32 * scripz_paragraph_get_codepoints(const scripz_paragraph * paragraph);
SCRIPZ_EXPORT const scripz_u32 * scripz_paragraph_get_indices(const scripz_paragraph * paragraph);
SCRIPZ_EXPORT const scripz_u8 * scripz_paragraph_get_levels(const scripz_paragraph * paragraph);
SCRIPZ_EXPORT const scripz_break_flag * scripz_paragraph_get_breaks(const scripz_paragraph * paragraph);

SCRIPZ_EXPORT scripz_result scripz_display_iter_init(
    scripz_display_iter ** iter,
    scripz_size buffer_len,
    void * buffer,
    scripz_size * required_size
);

SCRIPZ_EXPORT scripz_result scripz_display_iter_init_alloc(
    scripz_display_iter ** iter,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT void scripz_display_iter_deinit_alloc(
    scripz_display_iter * iter,
    const mems_allocator * allocator
);

SCRIPZ_EXPORT scripz_result scripz_display_iter_begin(
    scripz_display_iter * iter,
    const scripz_text * text,
    scripz_align align
);

SCRIPZ_EXPORT scripz_bool scripz_display_iter_next(
    scripz_display_iter * iter,
    scripz_display * display
);

#endif

#ifdef SCRIPZ_IMPLEMENTATION
#ifndef SCRIPZ_IMPLEMENTED
#define SCRIPZ_IMPLEMENTED

#define SCRIPZ_GUARD(ctx) do { \
    if (ctx->last_error != scripz_ok) return ctx->last_error; \
} while (0)

#define SCRIPZ_SET_ERROR(ctx, error) do { \
    ctx->last_error = error; \
    return ctx->last_error; \
} while (0)

#define SCRIPZ_BIDI_SENTINEL ((scripz_u32)-1)
#define SCRIPZ_BIDI_MAX_DEPTH 125
#define SCRIPZ_BIDI_MAX_BRACKET_DEPTH 63

// flags text styling features
typedef scripz_u32 scripz__flag;
typedef enum scripz__flags_enum
{
    scripz__flags_italic = 1u,
    scripz__flags_underline = (1u << 1u),
    scripz__flags_strike = (1u << 2u),
    scripz__flags_pixel_grid = (1u << 3u),
} scripz__flags_enum;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__u8_list
#define HWDS_ITEM scripz_u8
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__u32_list
#define HWDS_ITEM scripz_u32
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__i32_list
#define HWDS_ITEM scripz_i32
#include "hw_ds.h"

typedef struct scripz__string
{
    const char * data;
    scripz_size length;
} scripz__string;

typedef struct scripz__font
{
    scripz_size ttf_len;
    void * ttf;
    kbts_font font;
    hwotf_font otf;
    scripz_u32 font_index;
    scripz_u32 id;
    scripz_u32 family;
    scripz_u32 weight;
    // a variable font's wght axis range (weight, weight for a static font)
    scripz_u32 weight_min;
    scripz_u32 weight_max;
    scripz_u16 units_per_em;
    scripz_u16 ascent;
    scripz_u16 descent;
    scripz_i16 line_gap;
    scripz_bool italic;
    // on a pixel grid: its native pixel size (its smallest strike's, or its
    // em over its grid's unit), 0 for none
    scripz_u16 pixel_size;
} scripz__font;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__fonts
#define HWDS_ITEM scripz__font
#include "hw_ds.h"

static hwds_u32 scripz__string_hash(const scripz__string string)
{
    return hwsimd_hash32(string.data, (hwsimd_u32)string.length, 0u);
}

static hwds_bool scripz__string_equal(const scripz__string a, const scripz__string b)
{
    return (a.length == b.length) && (SCRIPZ_STRNCMP(a.data, b.data, a.length) == 0);
}

#define HWDS_HM_DECLARATION
#define HWDS_HM_IMPLEMENTATION
#define HWDS_NAME scripz__intern_map
#define HWDS_KEY scripz__string
#define HWDS_VALUE scripz_u32
#define HWDS_HASH scripz__string_hash
#define HWDS_EQUAL scripz__string_equal
#include "hw_ds.h"

typedef struct scripz__feature_pair
{
    scripz_feature feature;
    scripz_u16 value;
} scripz__feature_pair;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__feature_pairs
#define HWDS_ITEM scripz__feature_pair
#include "hw_ds.h"

typedef struct scripz__shape_state
{
    scripz_language language;
    scripz_direction direction;
} scripz__shape_state;

typedef struct scripz__variation
{
    scripz_u32 tag;
    float value;
} scripz__variation;

typedef struct scripz__scope
{
    float size;
    float line_height;
    float letter_spacing_x;
    // on a pixel grid: font units a pixel (0: each font's own)
    float pixel_unit;
    scripz_u32 weight;
    scripz__flag flags;
    scripz_language language;
    scripz_direction direction;
    scripz_u32 tag;

    // length of families at the current scope
    // compare to parent scope to get number of
    // families to pop when popping scope
    scripz_u32 families_len;
    const scripz_u32 * families;

    // total features_len
    // parent_scope->features_len = start, scope->features_len = end
    scripz_u32 features_len;
    // needed for determining if a span is in the same state as a scope
    scripz_u32 features_epoch;

    // unused entries stay zeroed: spans compare scopes bytewise
    scripz_u32 variations_len;
    scripz__variation variations[SCRIPZ_MAX_VARIATIONS];
} scripz__scope;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__scopes
#define HWDS_ITEM scripz__scope
#include "hw_ds.h"

typedef struct scripz__span
{
    scripz_u32 end_byte_index;
    scripz__scope scope;
    scripz_size features_len;
    const scripz__feature_pair * features;
} scripz__span;

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__spans
#define HWDS_ITEM scripz__span
#include "hw_ds.h"

#define HWDS_LIST_DECLARATION
#define HWDS_LIST_IMPLEMENTATION
#define HWDS_NAME scripz__font_stack
#define HWDS_ITEM kbts_font *
#include "hw_ds.h"

// a variable font instance's slot: its font and coords, their hash, and the
// slot's generation (bumped when it's reused, so its old ids stay unique)
typedef struct scripz__instance
{
    scripz_u32 font_id;
    scripz_u32 hash;
    scripz_u32 generation;
    scripz_i16 coords[SCRIPZ_MAX_AXES];
} scripz__instance;

struct scripz_fonts
{
    scripz__fonts fonts;
    // variable font instances (max_instances slots, the oldest reused when
    // full) and an open-addressed index of them (slot + 1, 0 empty)
    scripz__instance * instances;
    scripz_u16 * instance_index;
    scripz_u32 instance_index_mask;
    scripz_u32 instances_len;
    scripz_u32 instances_max;
    scripz_u32 instances_next;
    scripz_u32 * fonts_lookup;
    scripz_u32 default_family;
    // if false, must sort fonts before
    // searching for appropriate font face
    scripz_size epoch;
    scripz__intern_map intern_map;
    scripz_size intern_index;
    mems_bump arena;
    mems_bump names_arena;
};

typedef struct scripz__font_key
{
    scripz_u32 family;
    scripz_u32 weight;
    scripz_bool italic;
} scripz__font_key;

struct scripz_text
{
    const scripz_fonts * fonts;
    void * userdata;
    float width;
    float height;
    // encompasses paragraphs, runs, and glyphs
    scripz_size len;
    scripz_size paragraph_max_glyphs;
    scripz_size paragraphs_len;
    scripz_size runs_len;
    scripz_size glyphs_len;
    scripz_size paragraph_indices_offset;
    scripz_size run_indices_offset;
    scripz_size glyph_indices_offset;
    scripz_size visual_glyph_indices_offset;
    scripz_size scratch_levels_offset;
    scripz_size rects_len;
    scripz_size segment_x0_offset;
    scripz_size segment_x1_offset;
    scripz_size active_rects_offset;
    scripz_size rects_offset;
    scripz_size segments_offset;
    scripz_size segments_len;
    scripz_size line_indices_offset;
    scripz_size lines_len;
    scripz_size buffer_len;
    void * buffer;

    scripz_result last_error;
};

typedef struct scripz__iter
{
    const scripz_text * text;
    scripz_size index;
    scripz_size paragraphs_len;
    scripz_size paragraph_index;
    scripz_size runs_len;
    scripz_size run_index;
    scripz_size glyphs_len;
    scripz_size glyph_index;
    scripz_size segments_len;
    scripz_size segment_index;
    scripz_size segment_start_glyph;
    scripz_size segment_end_glyph;
} scripz__iter;

typedef enum scripz__display_iter_state
{
    scripz__display_iter_state_init = 0,
    scripz__display_iter_state_line = 1,
    scripz__display_iter_state_segment = 2,
    scripz__display_iter_state_glyph = 3,
    scripz__display_iter_state_done = 4,
} scripz__display_iter_state;

struct scripz_display_iter
{
    scripz__display_iter_state state;
    scripz_align align;
    scripz__iter iter;
    float pen_x, pen_y;
    const scripz_segment * segment;
    scripz_u32 line_index;
    scripz_u32 segment_index;
    scripz_size glyphs_index;
    scripz_size glyphs_len;
    const scripz_u32 * glyph_indices;
    const scripz_glyph * glyph;
    const scripz_glyph * stage_glyph;
};

typedef struct scripz__text_writer
{
    scripz_text * text;
    mems_bump bump;
    scripz_paragraph * paragraph;
    scripz_size paragraph_glyphs_len;
    scripz_run * run;
    scripz_glyph * glyph;
    scripz_u32 run_id;
    float max_line_width;
    scripz_size required_size;
    scripz_result last_error;
} scripz__text_writer;

typedef enum scripz__api_state
{
    scripz__api_state_init = 0,
    scripz__api_state_stream = 1,
} scripz__api_state;

typedef struct scripz__api_font_state
{
    const scripz_u32 * families;
    scripz_u32 weight;
    scripz_bool italic;
} scripz__api_font_state;

typedef struct scripz__api_shape_state
{
    scripz_language language;
    scripz_direction direction;
    scripz_u32 cluster;
} scripz__api_shape_state;

typedef enum scripz__bidi_class
{
    scripz__bidi_class_l = 0,
    scripz__bidi_class_r = 1,
    scripz__bidi_class_al = 2,
    scripz__bidi_class_en = 3,
    scripz__bidi_class_es = 4,
    scripz__bidi_class_et = 5,
    scripz__bidi_class_an = 6,
    scripz__bidi_class_cs = 7,
    scripz__bidi_class_nsm = 8,
    scripz__bidi_class_on = 9,
    scripz__bidi_class_b = 10,
    scripz__bidi_class_s = 11,
    scripz__bidi_class_ws = 12,
    scripz__bidi_class_bn = 13,
    scripz__bidi_class_lre = 14,
    scripz__bidi_class_rle = 15,
    scripz__bidi_class_lro = 16,
    scripz__bidi_class_rlo = 17,
    scripz__bidi_class_pdf = 18,
    scripz__bidi_class_lri = 19,
    scripz__bidi_class_rli = 20,
    scripz__bidi_class_fsi = 21,
    scripz__bidi_class_pdi = 22,
} scripz__bidi_class;

typedef struct scripz__bidi_state
{
    scripz_u8 level;
    scripz__bidi_class override;
    scripz_u32 isolate;
} scripz__bidi_state;

typedef enum scripz__bidi_bracket_kind
{
    scripz__bidi_bracket_kind_none = 0,
    scripz__bidi_bracket_kind_open = 1,
    scripz__bidi_bracket_kind_close = 2,
} scripz__bidi_bracket_kind;

typedef struct scripz__bidi_bracket_entry {
    scripz_u32 cp;
    scripz_u32 pair;
    scripz__bidi_bracket_kind kind;
} scripz__bidi_bracket_entry;

typedef struct scripz__bidi_bracket
{
    scripz_u32 pos;
    scripz_u32 canon;
} scripz__bidi_bracket;

typedef struct scripz__bidi_bracket_pair
{
    scripz_u32 o;
    scripz_u32 c;
} scripz__bidi_bracket_pair;

typedef struct scripz__bidi_buffers
{
    scripz_size codepoints_len;
    scripz_size codepoints_capacity;
    scripz_i32 * codepoint;
    scripz_u32 * byte_offset;
    scripz_u32 * match;
    scripz_u32 * index;
    scripz_u8 * cls;
    scripz_u8 * type;
    scripz_u8 * emb;
    scripz_u8 * level;
    scripz_u8 * removed;
    scripz_u8 * original_nsm;
    scripz_u32 * run_first;
    scripz_u32 * run_last;
    scripz_u32 * run_at;
    scripz__bidi_bracket_pair * bpairs;
    kbts_break_flags * break_flags;
    kbts_script * scripts;
} scripz__bidi_buffers;

struct scripz_api
{
    kbts_shape_context * shape_ctx;
    mems_bump shape_bump;
    mems_bump spans_bump;

    scripz_fonts * fonts;
    scripz__api_state state;
    scripz__api_font_state font_state;
    scripz__api_shape_state shape_state;
    scripz__text_writer writer;
    scripz_text * text;
    scripz__u8_list paragraph_utf8;
    scripz__bidi_buffers bidi;
    scripz__scopes scopes;
    scripz__spans spans;
    scripz__u32_list families;
    scripz__font_stack font_stack;
    scripz__feature_pairs features;
    scripz_u32 features_epoch;
    float default_size;
    scripz_size required_text_size;
};

static kbts_feature_tag scripz__kbts_feature_from_scripz(scripz_feature feature);

static scripz__font * scripz__fonts_lookup(
    const scripz_fonts * fonts,
    const scripz__font_key * key,
    scripz_size * const fonts_len
);

static const scripz_glyph * scripz__text_get_visual_glyph(const scripz_text * text, scripz_size index);

static void scripz__text_writer_init(
    scripz__text_writer * writer,
    scripz_text * text
);
static scripz_result scripz__text_writer_finish(scripz__text_writer * writer);
static scripz_result scripz__text_writer_begin_paragraph(
    scripz__text_writer * writer,
    const scripz_paragraph * paragraph,
    scripz_size utf8_len,
    const scripz_u8 * utf8,
    scripz_size codepoints_len,
    const scripz_i32 * codepoints,
    const scripz_u32 * indices,
    const scripz_u8 * level,
    const kbts_break_flags * breaks
);
static void scripz__text_writer_end_paragraph(scripz__text_writer * writer);
static scripz_result scripz__text_writer_begin_run(
    scripz__text_writer * writer,
    const scripz_run * run
);

static void scripz__text_writer_end_run(scripz__text_writer * writer);
static scripz_result scripz__text_writer_push_glyph(
    scripz__text_writer * writer,
    const scripz_glyph * glyph
);
static scripz_result scripz__text_writer_begin_flow(
    scripz__text_writer * writer,
    const scripz_flow_options * const options,
    scripz_u32 ** indices
);
static scripz_result scripz__text_writer_end_flow(scripz__text_writer * writer);
static scripz_result scripz__text_writer_push_segment(
    scripz__text_writer * writer,
    scripz_segment * segment
);

static void scripz__iter_init(scripz__iter * iter, const scripz_text * text);

static scripz_result scripz__flush(scripz_api * api);

static void scripz__iter_init(scripz__iter * iter, const scripz_text * text);

static scripz_bool scripz__iter_next_paragraph(
    scripz__iter * iter,
    const scripz_paragraph ** paragraph
);

static scripz_bool scripz__iter_next_run(
    scripz__iter * iter,
    const scripz_run ** run
);

static scripz_bool scripz__iter_next_glyph(
    scripz__iter * iter,
    const scripz_glyph ** glyph
);

static scripz_bool scripz__iter_next_all_glyphs(
    scripz__iter * iter,
    scripz_size * glyphs_len,
    const scripz_glyph ** glyphs
);

static scripz_bool scripz__iter_next_segment(
    scripz__iter * iter,
    const scripz_segment ** segment
);

static scripz_result scripz__iter_get_segment_glyphs(
    scripz__iter * iter,
    scripz_size * glyphs_len,
    const scripz_glyph *** glyphs,
    scripz_size buffer_len,
    void * buffer,
    scripz_size * required_size
);

static scripz__bidi_class scripz__bidi_uba_class(scripz_u32 codepoint);

static void scripz__bidi_resolve(
    scripz_size codepoints_len,
    scripz_direction paragraph_direction,
    scripz__bidi_buffers * bidi,
    scripz_u8 * out_base_level
);

static void scripz__bidi_resolve_utf8(
    scripz_size utf8_len,
    const scripz_u8 * utf8,
    scripz_direction paragraph_direction,
    scripz__bidi_buffers * bidi,
    scripz_u8 * out_base_level
);

static scripz_u8 scripz__get_unicode_bidirectional_class(scripz_u32 codepoint);

#define SCRIPZ_OPTIONS_DEFAULT_SHAPING_CAPACITY (1024 * 1024 * 4)
#define SCRIPZ_OPTIONS_DEFAULT_MAX_PARAGRAPH_BYTES (1024 * 64)
#define SCRIPZ_OPTIONS_DEFAULT_MAX_SPANS (1024 * 4)
#define SCRIPZ_OPTIONS_DEFAULT_SPANS_CAPACITY (1024 * 1024 * sizeof(scripz__feature_pair))
#define SCRIPZ_OPTIONS_DEFAULT_MAX_FEATURES (1024 * 1024)
#define SCRIPZ_OPTIONS_DEFAULT_MAX_FAMILIES (1024 * 1024)
#define SCRIPZ_OPTIONS_DEFAULT_MAX_FONT_FALLBACKS 32
#define SCRIPZ_OPTIONS_DEFAULT_MAX_SCOPES 512
#define SCRIPZ_OPTIONS_DEFAULT_SIZE 12.0f

SCRIPZ_EXPORT void scripz_options_init(scripz_options * const options)
{
    if (options->is_initialized) return;

    options->shaping_capacity = options->shaping_capacity == 0 ? SCRIPZ_OPTIONS_DEFAULT_SHAPING_CAPACITY : options->shaping_capacity;
    options->max_paragraph_bytes = options->max_paragraph_bytes == 0 ? SCRIPZ_OPTIONS_DEFAULT_MAX_PARAGRAPH_BYTES : options->max_paragraph_bytes;
    options->max_scopes = options->max_scopes == 0 ? SCRIPZ_OPTIONS_DEFAULT_MAX_SCOPES : options->max_scopes;
    options->max_spans = options->max_spans == 0 ? SCRIPZ_OPTIONS_DEFAULT_MAX_SPANS : options->max_spans;
    options->spans_capacity = options->spans_capacity == 0 ? SCRIPZ_OPTIONS_DEFAULT_SPANS_CAPACITY : options->spans_capacity;
    options->max_families = options->max_families == 0 ? SCRIPZ_OPTIONS_DEFAULT_MAX_FAMILIES : options->max_families;
    options->max_font_fallbacks = options->max_font_fallbacks == 0 ? SCRIPZ_OPTIONS_DEFAULT_MAX_FONT_FALLBACKS : options->max_font_fallbacks;
    options->max_features = options->max_features == 0 ? SCRIPZ_OPTIONS_DEFAULT_MAX_FEATURES : options->max_features;
    options->default_size = options->default_size == 0.0f ? SCRIPZ_OPTIONS_DEFAULT_SIZE : options->default_size;

    options->is_initialized = scripz_true;
}

static void scripz__kbts_bump_allocator(void *data, kbts_allocator_op *op)
{
    mems_bump * const bump = (mems_bump *)data;

    switch (op->Kind)
    {
        case KBTS_ALLOCATOR_OP_KIND_ALLOCATE:
        {
            op->Allocate.Pointer = mems_bump_alloc(bump, MEMS_ALIGN_DEFAULT, op->Allocate.Size);
            break;
        }
        case KBTS_ALLOCATOR_OP_KIND_FREE:
        {
            mems_bump_free(bump, op->Free.Pointer);
            break;
        }
    }
}

static scripz_result scripz__bidi_buffers_init(
    scripz__bidi_buffers * const buffers,
    const scripz_size capacity,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    *required_size = 0;
    *required_size += capacity * sizeof(scripz_u32); // codepoint
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += capacity * sizeof(scripz_u32); // byte_offset
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += capacity * sizeof(scripz_u32); // match
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += capacity * sizeof(scripz_u32); // index
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += capacity * sizeof(scripz_u8); // class
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += capacity * sizeof(scripz_u8); // type
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += capacity * sizeof(scripz_u8); // emb
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += capacity * sizeof(scripz_u8); // level
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += capacity * sizeof(scripz_u8); // removed
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += capacity * sizeof(scripz_u8); // original_nsm
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += capacity * sizeof(scripz_u32); // run_first
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += capacity * sizeof(scripz_u32); // run_last
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += capacity * sizeof(scripz_u32); // run_at
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz__bidi_bracket_pair));
    *required_size += capacity * sizeof(scripz__bidi_bracket_pair); // bpairs
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(kbts_break_flags));
    *required_size += capacity * sizeof(kbts_break_flags); // break flags
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(kbts_script));
    *required_size += capacity * sizeof(kbts_script); // breaks

    if (buffer_len < *required_size) return scripz_alloc;

    scripz_size buffer_offset = 0;

    *buffers = (scripz__bidi_buffers){
        .codepoints_capacity = capacity,
    };

    buffers->codepoint = (scripz_i32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_u32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    buffers->byte_offset = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_u32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    buffers->match = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_i32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    buffers->index = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_i32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    buffers->cls = (scripz_u8 *)buffer + buffer_offset;
    buffer_offset += capacity * sizeof(scripz_u8);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    buffers->type = (scripz_u8 *)buffer + buffer_offset;
    buffer_offset += capacity * sizeof(scripz_u8);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    buffers->emb = (scripz_u8 *)buffer + buffer_offset;
    buffer_offset += capacity * sizeof(scripz_u8);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    buffers->level = (scripz_u8 *)buffer + buffer_offset;
    buffer_offset += capacity * sizeof(scripz_u8);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    buffers->removed = (scripz_u8 *)buffer + buffer_offset;
    buffer_offset += capacity * sizeof(scripz_u8);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    buffers->original_nsm = (scripz_u8 *)buffer + buffer_offset;
    buffer_offset += capacity * sizeof(scripz_u8);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    buffers->run_first = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_u32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    buffers->run_last = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_u32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    buffers->run_at = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz_u32);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz__bidi_bracket_pair));

    buffers->bpairs = (scripz__bidi_bracket_pair *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(scripz__bidi_bracket_pair);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(kbts_break_flags));

    buffers->break_flags = (kbts_break_flags *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(kbts_break_flags);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(kbts_break));

    buffers->scripts = (kbts_script *)((scripz_u8 *)buffer + buffer_offset);
    buffer_offset += capacity * sizeof(kbts_script);

    SCRIPZ_ASSERT(buffer_offset == *required_size);

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_api_init(
    scripz_api ** const api,
    const scripz_options * const options,
    scripz_fonts * const fonts,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    scripz_options options2 = options == SCRIPZ_NULL ? (scripz_options){0} : *options;
    scripz_options_init(&options2);

    scripz_size required_shape_context_size,
        required_spans_size,
        required_scopes_size,
        required_families_size,
        required_font_stack_size,
        required_features_size,
        required_paragraph_utf8_size,
        required_bidi_buffers_size;

    required_shape_context_size = (scripz_size)kbts_SizeOfShapeContext();

    SCRIPZ_ENSURE(scripz__spans_init(
        SCRIPZ_NULL,
        options2.max_spans,
        0,
        SCRIPZ_NULL,
        &required_spans_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__scopes_init(
        SCRIPZ_NULL,
        options2.max_scopes,
        0,
        SCRIPZ_NULL,
        &required_scopes_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__u32_list_init(
        SCRIPZ_NULL,
        options2.max_families,
        0,
        SCRIPZ_NULL,
        &required_families_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__font_stack_init(
        SCRIPZ_NULL,
        options2.max_font_fallbacks,
        0,
        SCRIPZ_NULL,
        &required_font_stack_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__feature_pairs_init(
        SCRIPZ_NULL,
        options2.max_features,
        0,
        SCRIPZ_NULL,
        &required_features_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__u8_list_init(
        SCRIPZ_NULL,
        options2.max_paragraph_bytes,
        0,
        SCRIPZ_NULL,
        &required_paragraph_utf8_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__bidi_buffers_init(
        SCRIPZ_NULL,
        options2.max_paragraph_bytes,
        0,
        SCRIPZ_NULL,
        &required_bidi_buffers_size
    ) == scripz_alloc);

    *required_size = 0;
    *required_size += sizeof(scripz_api);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += options2.shaping_capacity;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_shape_context_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(kbts_break_flags));
    *required_size += required_spans_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += options2.spans_capacity;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz__scope));
    *required_size += required_scopes_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += required_families_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(kbts_font *));
    *required_size += required_font_stack_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz__feature_pair));
    *required_size += required_features_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u8));
    *required_size += required_paragraph_utf8_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_bidi_buffers_size;

    if (buffer_len < *required_size) return scripz_alloc;

    SCRIPZ_ASSERT(fonts != SCRIPZ_NULL);

    scripz_size buffer_offset = 0;

    *api = (scripz_api *)((scripz_u8 *)buffer + buffer_offset);
    **api = (scripz_api){
        .default_size = options2.default_size,
        .fonts = fonts,
    };

    buffer_offset += sizeof(scripz_api);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_bump_init(
        &(*api)->shape_bump,
        options2.shaping_capacity,
        (void *)((scripz_u8 *)buffer + buffer_offset)
    );

    buffer_offset += options2.shaping_capacity;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    (*api)->shape_ctx = (kbts_shape_context *)((scripz_u8 *)buffer + buffer_offset);

    buffer_offset += required_shape_context_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz__span));

    SCRIPZ_ENSURE(scripz__spans_init(
        &(*api)->spans,
        options2.max_spans,
        required_spans_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_spans_size
    ) == hwds_ok);

    buffer_offset += required_spans_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_bump_init(
        &(*api)->spans_bump,
        options2.spans_capacity,
        (void *)((scripz_u8 *)buffer + buffer_offset)
    );

    buffer_offset += options2.spans_capacity;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz__scope));

    SCRIPZ_ENSURE(scripz__scopes_init(
        &(*api)->scopes,
        options2.max_scopes,
        required_scopes_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_scopes_size
    ) == hwds_ok);

    buffer_offset += required_scopes_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    SCRIPZ_ENSURE(scripz__u32_list_init(
        &(*api)->families,
        options2.max_families,
        required_families_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_families_size
    ) == hwds_ok);

    buffer_offset += required_families_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(kbts_font *));

    SCRIPZ_ENSURE(scripz__font_stack_init(
        &(*api)->font_stack,
        options2.max_font_fallbacks,
        required_font_stack_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_font_stack_size
    ) == hwds_ok);

    buffer_offset += required_font_stack_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz__feature_pair));

    SCRIPZ_ENSURE(scripz__feature_pairs_init(
        &(*api)->features,
        options2.max_features,
        required_features_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_features_size
    ) == hwds_ok);

    buffer_offset += required_features_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u8));

    SCRIPZ_ENSURE(scripz__u8_list_init(
        &(*api)->paragraph_utf8,
        options2.max_paragraph_bytes,
        required_paragraph_utf8_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_paragraph_utf8_size
    ) == hwds_ok);

    buffer_offset += required_paragraph_utf8_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    SCRIPZ_ENSURE(scripz__bidi_buffers_init(
        &(*api)->bidi,
        options2.max_paragraph_bytes,
        required_bidi_buffers_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_bidi_buffers_size
    ) == scripz_ok);

    buffer_offset += required_bidi_buffers_size;
    SCRIPZ_ASSERT(buffer_offset == *required_size);

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_api_init_alloc(
    scripz_api ** const api,
    const scripz_options * const options,
    scripz_fonts * const fonts,
    const mems_allocator * const allocator
)
{
    scripz_size required_size;

    SCRIPZ_ENSURE(scripz_api_init(
        SCRIPZ_NULL,
        options,
        SCRIPZ_NULL,
        0,
        SCRIPZ_NULL,
        &required_size
    ) == scripz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == SCRIPZ_NULL) return scripz_alloc;

    SCRIPZ_ENSURE(scripz_api_init(
        api,
        options,
        fonts,
        required_size,
        buffer,
        &required_size
    ) == scripz_ok);

    return scripz_ok;
}

SCRIPZ_EXPORT void scripz_api_deinit_alloc(
    scripz_api * const api,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, (void *)api);
}

static scripz_u32 scripz__set_flag(const scripz_u32 flags, const scripz__flag flag, const scripz_bool enabled)
{
    return (flags & ~flag) | (enabled * flag);
}

static scripz_bool scripz__get_flag(const scripz_u32 flags, const scripz__flag flag)
{
    return (flags & flag) != 0;
}

static scripz__scope * scripz__push_scope(scripz_api * const api)
{
    scripz__scope * scope = scripz__scopes_append(&api->scopes);
    if (scope == SCRIPZ_NULL) return SCRIPZ_NULL;

    return scope;
}

static scripz__scope * scripz__pop_scope(scripz_api * const api)
{
    SCRIPZ_ASSERT(api->scopes.len > 1);
    return scripz__scopes_pop(&api->scopes);
}

static scripz__scope * scripz__get_parent_scope(scripz_api * const api)
{
    SCRIPZ_ASSERT(api->scopes.len >= 2);
    return (api->scopes.len >= 2) ?
        &api->scopes.items[api->scopes.len - 2] :
        SCRIPZ_NULL;
}

static scripz__scope * scripz__get_scope(scripz_api * const api)
{
    SCRIPZ_ASSERT(api->scopes.len >= 1);
    return &api->scopes.items[api->scopes.len - 1];
}

static void scripz__pop_span(
    scripz_api * const api,
    const scripz__span * const span
)
{
    // pop all features
    for (scripz_size i = 0; i < span->features_len; i++)
    {
        const scripz__feature_pair * const feature = span->features + i;
        kbts_ShapePopFeature(api->shape_ctx, scripz__kbts_feature_from_scripz(feature->feature));
    }
}

static scripz_result scripz__sync_span(
    scripz_api * const api,
    const scripz__span * const span
)
{
    scripz__font_stack_reset(&api->font_stack);

    // push all fonts
    const scripz_bool italic = scripz__get_flag(span->scope.flags, scripz__flags_italic);
    for (scripz_size i = 0; i < span->scope.families_len; i++)
    {
        // first font is most desired, should be pushed last
        scripz_size index = span->scope.families_len - i - 1;
        const scripz_u32 family = span->scope.families[index];

        if (family == SCRIPZ_UNKNOWN_FAMILY) continue;

        scripz_size fonts_len;
        scripz__font * const fonts = scripz__fonts_lookup(api->text->fonts, &(scripz__font_key){
            .family = family,
            .weight = span->scope.weight,
            .italic = italic,
        }, &fonts_len);
        if (fonts == SCRIPZ_NULL) return scripz_error;

        for (scripz_size j = 0; j < fonts_len; j++)
        {
            kbts_font ** push_font = scripz__font_stack_append(&api->font_stack);
            if (push_font == SCRIPZ_NULL) return scripz_alloc;
            *push_font = &fonts[j].font;
        }
    }

    // push all features
    for (scripz_size i = 0; i < span->features_len; i++)
    {
        const scripz__feature_pair * const feature = span->features + i;
        kbts_ShapePushFeature(api->shape_ctx, scripz__kbts_feature_from_scripz(feature->feature), (int)feature->value);
    }

    api->font_state = (scripz__api_font_state){
        .families = span->scope.families,
        .weight = span->scope.weight,
        .italic = italic,
    };

    return scripz_ok;
}

static kbts_feature_tag scripz__kbts_feature_from_scripz(const scripz_feature feature)
{
    switch (feature)
    {
        case scripz_feature_standard_ligatures: return KBTS_FEATURE_TAG_liga;
        case scripz_feature_contextual_ligatures: return KBTS_FEATURE_TAG_clig;
        case scripz_feature_discretionary_ligatures: return KBTS_FEATURE_TAG_dlig;
        case scripz_feature_historical_ligatures: return KBTS_FEATURE_TAG_hlig;

        case scripz_feature_kerning: return KBTS_FEATURE_TAG_kern;
        case scripz_feature_contextual_alternates: return KBTS_FEATURE_TAG_calt;

        case scripz_feature_small_caps: return KBTS_FEATURE_TAG_smcp;
        case scripz_feature_caps_to_small_caps: return KBTS_FEATURE_TAG_c2sc;
        case scripz_feature_petite_caps: return KBTS_FEATURE_TAG_pcap;
        case scripz_feature_caps_to_petite_caps: return KBTS_FEATURE_TAG_c2pc;
        case scripz_feature_case_sensitive_forms: return KBTS_FEATURE_TAG_case;
        case scripz_feature_titling: return KBTS_FEATURE_TAG_titl;
        case scripz_feature_unicase: return KBTS_FEATURE_TAG_unic;

        case scripz_feature_lining_figures: return KBTS_FEATURE_TAG_lnum;
        case scripz_feature_oldstyle_figures: return KBTS_FEATURE_TAG_onum;
        case scripz_feature_tabular_figures: return KBTS_FEATURE_TAG_tnum;
        case scripz_feature_proportional_figures: return KBTS_FEATURE_TAG_pnum;
        case scripz_feature_slashed_zero: return KBTS_FEATURE_TAG_zero;
        case scripz_feature_fractions: return KBTS_FEATURE_TAG_frac;
        case scripz_feature_alternative_fractions: return KBTS_FEATURE_TAG_afrc;
        case scripz_feature_superscript: return KBTS_FEATURE_TAG_sups;
        case scripz_feature_subscript: return KBTS_FEATURE_TAG_subs;
        case scripz_feature_scientific_inferiors: return KBTS_FEATURE_TAG_sinf;
        case scripz_feature_ordinals: return KBTS_FEATURE_TAG_ordn;

        case scripz_feature_historical_forms: return KBTS_FEATURE_TAG_hist;

        case scripz_feature_all_alternates: return KBTS_FEATURE_TAG_aalt;
        case scripz_feature_stylistic_alternates: return KBTS_FEATURE_TAG_salt;
        case scripz_feature_annotation_forms: return KBTS_FEATURE_TAG_nalt;
        case scripz_feature_ornaments: return KBTS_FEATURE_TAG_ornm;
        case scripz_feature_swash: return KBTS_FEATURE_TAG_swsh;
        default: break;
    }

    if (feature >= scripz_feature_stylistic_set_1 && feature <= scripz_feature_stylistic_set_20)
    {
        scripz_u16 n = 1u + (scripz_u16)(feature - scripz_feature_stylistic_set_1);
        return (kbts_feature_tag)KBTS_FOURCC('s', 's', '0' + n / 10u, '0' + n % 10u);
    }

    if (feature >= scripz_feature_character_variant_1 && feature <= scripz_feature_character_variant_99)
    {
        scripz_u16 n = 1u + (scripz_u16)(feature - scripz_feature_character_variant_1);
        return (kbts_feature_tag)KBTS_FOURCC('c', 'v', '0' + n / 10u, '0' + n % 10u);
    }

    SCRIPZ_PANIC("unknown feature %hu", feature);
}

SCRIPZ_EXPORT scripz_result scripz_begin(
    scripz_api * const api,
    scripz_text * const text
)
{
    SCRIPZ_ASSERT(api->state == scripz__api_state_init);

    text->fonts = api->fonts;

    SCRIPZ_ASSERT(text->fonts->default_family != SCRIPZ_UNKNOWN_FAMILY);

    mems_bump_reset(&api->shape_bump);
    scripz_text_reset(text);
    scripz__spans_reset(&api->spans);
    scripz__scopes_reset(&api->scopes);
    scripz__u32_list_reset(&api->families);
    scripz__feature_pairs_reset(&api->features);
    mems_bump_reset(&api->spans_bump);
    scripz__u8_list_reset(&api->paragraph_utf8);

    api->shape_ctx = kbts_PlaceShapeContext(scripz__kbts_bump_allocator, &api->shape_bump, (void *)api->shape_ctx);
    api->state = scripz__api_state_stream;
    api->font_state = (scripz__api_font_state){0};
    api->shape_state = (scripz__api_shape_state){0};
    scripz__text_writer_init(&api->writer, text);
    api->text = text;
    api->required_text_size = 0;
    api->features_epoch = 0;
    text->last_error = scripz_ok;

    scripz__scope * const default_scope = scripz__scopes_append(&api->scopes);
    scripz_u32 * default_families = scripz__u32_list_append(&api->families);
    *default_families = text->fonts->default_family;
    *default_scope = (scripz__scope){
        .families_len = 1,
        .families = default_families,
        .weight = SCRIPZ_NORMAL_FONT_WEIGHT,
        .size = api->default_size,
    };

    return scripz_ok;
}

static kbts_font * scripz__font_for_grapheme(
    const scripz_size fonts_len,
    kbts_font ** const fonts,
    const scripz_size codepoints_len,
    const scripz_i32 * const codepoints
)
{
    for (scripz_size i = fonts_len; i-- > 0;)
    {
        kbts_font * font = fonts[i];
        kbts_font_coverage_test test = {0};
        kbts_FontCoverageTestBegin(&test, font);
            for (scripz_size j = 0; j < codepoints_len; j++)
            {
                kbts_FontCoverageTestCodepoint(&test, codepoints[j]);
            }
        if (kbts_FontCoverageTestEnd(&test)) return font;
    }

    return fonts[0];
}

SCRIPZ_EXPORT scripz_result scripz_end(scripz_api * const api)
{
    scripz_result result = api->text->last_error;
    if (result != scripz_ok) goto end;

    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);
    api->state = scripz__api_state_init;

    if (api->paragraph_utf8.len > 0)
    {
        result = scripz__flush(api);
        if (result != scripz_ok) goto end;
    }

    result = scripz__text_writer_finish(&api->writer);
    if (result != scripz_ok) goto end;

    end:
    {
        api->state = scripz__api_state_init;
        return result;
    }
}

SCRIPZ_EXPORT scripz_result scripz_push_scope(scripz_api * const api)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const parent_scope = scripz__get_scope(api);
    scripz__scope * const scope = scripz__push_scope(api);
    if (scope == SCRIPZ_NULL) SCRIPZ_SET_ERROR(api->text, scripz_alloc);

    *scope = *parent_scope;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_pop_scope(scripz_api * const api)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__pop_scope(api);
    scripz__scope * const parent_scope = scripz__get_scope(api);
    api->features.len = parent_scope->features_len;

    return scripz_ok;
}

static const scripz_u32 * scripz__fonts_get_family_n(
    const scripz_fonts * const fonts,
    const char * const family,
    const scripz_size family_len
)
{
    return scripz__intern_map_get(&fonts->intern_map, (scripz__string){
        .data = family,
        .length = family_len,
    });
}

SCRIPZ_EXPORT scripz_result scripz_set_family(scripz_api * const api, const char * const name)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->families_len = 0;
    scope->families = SCRIPZ_NULL;

    // (each of its ';'-separated names, trimmed of spaces; one not found
    // skipped; never read past its end)
    int start = 0, end = 0;
    while (name[end] != 0)
    {
        int trim_end = start - 1;
        scripz_bool is_trimming = scripz_true;
        while (name[end] != 0 && name[end] != ';')
        {
            if (name[end] == ' ')
            {
                if (is_trimming) start = end + 1;
            }
            else
            {
                trim_end = end;
                is_trimming = scripz_false;
            }
            end++;
        }

        const scripz_u32 * const family = trim_end >= start ? scripz__fonts_get_family_n(
            api->text->fonts,
            name + start,
            (scripz_size)(trim_end - start + 1)
        ) : SCRIPZ_NULL;
        if (family != SCRIPZ_NULL)
        {
            scripz_u32 * const add_family = scripz__u32_list_append(&api->families);
            *add_family = *family;
            scope->families_len++;
            if (scope->families == SCRIPZ_NULL) scope->families = add_family;
        }

        if (name[end] == ';') end++;
        start = end;
    }

    // need at least one valid font
    // may turn this into an option to automatically push the default font later
    if (scope->families_len == 0) SCRIPZ_SET_ERROR(api->text, scripz_error);

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_size(scripz_api * const api, const float size)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->size = size;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_line_height(scripz_api * const api, const float line_height)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->line_height = line_height;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_letter_spacing_x(scripz_api * const api, const float letter_spacing_x)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->letter_spacing_x = letter_spacing_x;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_pixel_grid(scripz_api * const api, const scripz_bool enabled)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->flags = enabled ? (scope->flags | scripz__flags_pixel_grid) : (scope->flags & ~(scripz__flag)scripz__flags_pixel_grid);

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_pixel_unit(scripz_api * const api, const float unit)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->pixel_unit = unit > 0.0f ? unit : 0.0f;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_weight(scripz_api * const api, const scripz_u32 weight)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->weight = weight;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_italic(scripz_api * const api, const scripz_bool enabled)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    const scripz__flag new_flags = scripz__set_flag(scope->flags, scripz__flags_italic, enabled);
    scope->flags = new_flags;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_underline(scripz_api * const api, const scripz_bool enabled)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    const scripz__flag new_flags = scripz__set_flag(scope->flags, scripz__flags_underline, enabled);
    scope->flags = new_flags;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_strike(scripz_api * const api, const scripz_bool enabled)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    const scripz__flag new_flags = scripz__set_flag(scope->flags, scripz__flags_strike, enabled);
    scope->flags = new_flags;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_feature(scripz_api * const api, const scripz_feature feature, const scripz_u16 value)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scripz__feature_pair * const pair = scripz__feature_pairs_append(&api->features);
    if (pair == SCRIPZ_NULL) SCRIPZ_SET_ERROR(api->text, scripz_alloc);

    *pair = (scripz__feature_pair){
        .feature = feature,
        .value = value,
    };
    scope->features_len++;
    scope->features_epoch = api->features_epoch++;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_language(scripz_api * const api, const scripz_language language)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->language = language;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_direction(scripz_api * const api, const scripz_direction direction)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->direction = direction;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_variation(scripz_api * const api, const scripz_u32 tag, const float value)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    for (scripz_u32 i = 0; i < scope->variations_len; i++)
    {
        if (scope->variations[i].tag != tag) continue;
        scope->variations[i].value = value;
        return scripz_ok;
    }
    if (scope->variations_len >= SCRIPZ_MAX_VARIATIONS) SCRIPZ_SET_ERROR(api->text, scripz_error);
    scope->variations[scope->variations_len++] = (scripz__variation){ .tag = tag, .value = value };

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_set_tag(scripz_api * const api, const scripz_u32 tag)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    scripz__scope * const scope = scripz__get_scope(api);
    scope->tag = tag;

    return scripz_ok;
}

static kbts_direction scripz__kbts_direction_from_scripz(const scripz_direction direction)
{
    switch (direction)
    {
        case scripz_direction_none: return KBTS_DIRECTION_DONT_KNOW;
        case scripz_direction_ltr: return KBTS_DIRECTION_LTR;
        case scripz_direction_rtl: return KBTS_DIRECTION_RTL;
        default: SCRIPZ_PANIC("unknown direction");
    }
}

// (rounding without the C library: values a text's, well inside an i32)
static float scripz__floor(const float v)
{
    const float i = (float)(scripz_i32)v;
    return i > v ? i - 1.0f : i;
}

static float scripz__round(const float v) { return scripz__floor(v + 0.5f); }

// a font's native pixel size: its smallest strike's, or its em over its
// grid's unit (unit, or its own: hwotf_pixel_unit); 0 for none
static scripz_u16 scripz__font_pixel_size(const hwotf_font * const otf, const scripz_u32 units_per_em, const float unit)
{
    scripz_u32 best = 0;
    if (unit <= 0.0f)
    {
        for (hwotf_u32 i = 0; i < hwotf_strike_count(otf); i++)
        {
            hwotf_strike strike;
            if (hwotf_get_strike(otf, i, &strike) != hwotf_ok || strike.ppem_y == 0u) continue;
            if (best == 0u || strike.ppem_y < best) best = strike.ppem_y;
        }
        if (best > 0u) return (scripz_u16)best;
    }
    const float u = unit > 0.0f ? unit : (float)hwotf_pixel_unit(otf);
    if (u <= 0.0f) return 0;
    const float px = scripz__round((float)units_per_em / u);
    return px >= 1.0f && px <= 4096.0f ? (scripz_u16)px : 0;
}

// a run's grid: off (k 0, units scaled by scale), on with a native size
// (units rounded to its pixels, each k pixels), or on without one (units
// rounded to whole pixels)
typedef struct scripz__grid
{
    float k, px, scale; // its multiple, its pixels a unit (native / em), units to pixels
    scripz_bool on;
} scripz__grid;

static scripz__grid scripz__grid_of(const scripz__font * const font, const scripz__scope * const scope, const float units_per_em)
{
    scripz__grid g = { .scale = scope->size / units_per_em };
    if ((scope->flags & scripz__flags_pixel_grid) == 0u || font == SCRIPZ_NULL) return g;
    g.on = scripz_true;
    const float native = scope->pixel_unit > 0.0f ?
        (float)scripz__font_pixel_size(&font->otf, font->units_per_em, scope->pixel_unit) :
        (float)font->pixel_size;
    if (native <= 0.0f) return g;
    g.k = SCRIPZ_MAX(1.0f, scripz__floor(scope->size / native + 1e-4f));
    g.px = native / units_per_em;
    g.scale = g.k * g.px;
    return g;
}

// font units as pixels on a run's grid
static float scripz__grid_units(const scripz__grid * const g, const float units)
{
    if (!g->on) return units * g->scale;
    if (g->k == 0.0f) return scripz__round(units * g->scale);
    return scripz__round(units * g->px) * g->k;
}

// pixels as pixels on a run's grid: whole ones (its font's, each k)
static float scripz__grid_pixels(const scripz__grid * const g, const float pixels)
{
    if (!g->on) return pixels;
    const float k = g->k > 0.0f ? g->k : 1.0f;
    return scripz__round(pixels / k) * k;
}

// pixels of a shaped run as its grid has them (whole font pixels on one)
static float scripz__run_pixels(const scripz_run * const run, const float pixels)
{
    if ((run->flags & scripz_run_flag_pixel_grid) == 0u) return pixels;
    const float k = run->pixel_scale > 0u ? (float)run->pixel_scale : 1.0f;
    return scripz__round(pixels / k) * k;
}

// a line's ascent and descent and its leading split over and under it (on
// a grid: the leading's half rounded down, at its native size)
static void scripz__line_metrics(
    const scripz__grid * const g, const float line_height, const float ascent, const float descent, const float line_gap,
    float * const over, float * const under
)
{
    const float leading = line_height > 0.0f ? scripz__grid_pixels(g, line_height) - (ascent + descent) : line_gap;
    float half = leading * 0.5f;
    if (g->on)
    {
        const float k = g->k > 0.0f ? g->k : 1.0f;
        half = scripz__floor(leading / k * 0.5f) * k;
    }
    *over = ascent + half;
    *under = descent + (leading - half);
}

static void scripz__paragraph_strut(
    scripz_api * const api,
    const scripz__scope * const scope,
    float * const over,
    float * const under
)
{
    scripz_size fonts_len;
    scripz__font * const fonts = scripz__fonts_lookup(
        api->text->fonts,
        &(scripz__font_key){
            .family = scope->families[0],
            .weight = scope->weight,
            .italic = scope->flags & scripz__flags_italic,
        }, &fonts_len
    );
    if (fonts == SCRIPZ_NULL)
    {
        *over = 0.0f;
        *under = 0.0f;
        return;
    }

    kbts_font_info2_1 info;
    info.Base.Size = sizeof(info);
    kbts_GetFontInfo2(&fonts->font, &info.Base);

    const scripz__grid g = scripz__grid_of(fonts, scope, (float)info.UnitsPerEm);
    const float ascent = scripz__grid_units(&g, (float)info.Ascent);
    const float descent = -scripz__grid_units(&g, (float)info.Descent);
    scripz__line_metrics(&g, scope->line_height, ascent, descent, scripz__grid_units(&g, (float)info.LineGap), over, under);
}

// A variable font's axis values for a span, in user units, one per axis (up to SCRIPZ_MAX_AXES):
// the scope's variations, else wght from the weight, opsz from the size and ital (or slnt) from
// the italic style. Returns the axis count, 0 for a static font.
static scripz_u32 scripz__font_variations(
    const scripz__font * const font,
    const scripz__scope * const scope,
    kbts_variation * const variations,
    float * const user
)
{
    scripz_u32 axes = hwotf_axis_count(&font->otf);
    if (axes > SCRIPZ_MAX_AXES) axes = SCRIPZ_MAX_AXES;
    const scripz_bool italic = scripz__get_flag(scope->flags, scripz__flags_italic) && !font->italic;
    scripz_bool has_ital = scripz_false;
    for (scripz_u32 a = 0; a < axes; a++)
    {
        hwotf_axis axis;
        hwotf_get_axis(&font->otf, a, &axis);
        has_ital |= axis.tag == HWOTF_TAG('i', 't', 'a', 'l');
    }
    for (scripz_u32 a = 0; a < axes; a++)
    {
        hwotf_axis axis;
        hwotf_get_axis(&font->otf, a, &axis);
        float value = axis.def;
        if (axis.tag == HWOTF_TAG('w', 'g', 'h', 't')) value = (float)scope->weight;
        else if (axis.tag == HWOTF_TAG('o', 'p', 's', 'z')) value = scope->size;
        else if (axis.tag == HWOTF_TAG('i', 't', 'a', 'l') && italic) value = 1.0f;
        // CSS's oblique angle, slnt counts clockwise as negative
        else if (axis.tag == HWOTF_TAG('s', 'l', 'n', 't') && italic && !has_ital) value = -14.0f;
        for (scripz_u32 v = 0; v < scope->variations_len; v++)
        {
            if (scope->variations[v].tag == axis.tag) value = scope->variations[v].value;
        }
        user[a] = value;
        // kbts tags put the first letter in the low byte, hw_otf's in the high byte
        const hwotf_u32 t = axis.tag;
        variations[a] = (kbts_variation){ .Tag = KBTS_FOURCC(t >> 24, (t >> 16) & 0xFFu, (t >> 8) & 0xFFu, t & 0xFFu), .Value = value };
    }
    return axes;
}

// where the index holds slot (its probe ended there), or at an empty entry
static scripz_u32 scripz__instance_index_find(const scripz_fonts * const fonts, const scripz_u32 hash, const scripz_u32 slot)
{
    scripz_u32 i = hash & fonts->instance_index_mask;
    while (fonts->instance_index[i] != 0u && fonts->instance_index[i] != slot + 1u) i = (i + 1u) & fonts->instance_index_mask;
    return i;
}

// slot's entry out of the index, the probes after it shifted back over the gap
static void scripz__instance_index_remove(scripz_fonts * const fonts, const scripz_u32 slot)
{
    const scripz_u32 mask = fonts->instance_index_mask;
    scripz_u32 gap = scripz__instance_index_find(fonts, fonts->instances[slot].hash, slot);
    for (scripz_u32 i = (gap + 1u) & mask; fonts->instance_index[i] != 0u; i = (i + 1u) & mask)
    {
        const scripz_u32 home = fonts->instances[fonts->instance_index[i] - 1u].hash & mask;
        // it moves into the gap unless its home lies after the gap, up to it
        if (((i - home) & mask) >= ((i - gap) & mask))
        {
            fonts->instance_index[gap] = fonts->instance_index[i];
            gap = i;
        }
    }
    fonts->instance_index[gap] = 0u;
}

// A font and coords' instance id (0 for the default: all zero coords): its
// slot + 1 | the slot's generation << 32. A new instance takes a free slot,
// or the oldest one's when full.
static scripz_u64 scripz__fonts_instance(scripz_fonts * const fonts, const scripz_u32 font_id, const scripz_i16 coords[SCRIPZ_MAX_AXES])
{
    scripz_bool any = scripz_false;
    for (scripz_u32 a = 0; a < SCRIPZ_MAX_AXES; a++) any |= coords[a] != 0;
    if (!any || fonts->instances_max == 0u) return 0u;

    const scripz_u32 hash = hwsimd_hash32(coords, sizeof(scripz_i16) * SCRIPZ_MAX_AXES, font_id);
    const scripz_u32 mask = fonts->instance_index_mask;
    scripz_u32 i = hash & mask;
    for (; fonts->instance_index[i] != 0u; i = (i + 1u) & mask)
    {
        const scripz_u32 slot = fonts->instance_index[i] - 1u;
        const scripz__instance * const instance = &fonts->instances[slot];
        if (
            instance->hash == hash && instance->font_id == font_id &&
            SCRIPZ_MEMCMP(instance->coords, coords, sizeof(instance->coords)) == 0
        )
        {
            return (scripz_u64)(slot + 1u) | (scripz_u64)instance->generation << 32;
        }
    }

    scripz_u32 slot;
    if (fonts->instances_len < fonts->instances_max)
    {
        slot = fonts->instances_len++;
    }
    else
    {
        slot = fonts->instances_next;
        fonts->instances_next = (slot + 1u) % fonts->instances_max;
        scripz__instance_index_remove(fonts, slot);
        fonts->instances[slot].generation++;
        // (the removal may have shifted an entry into this probe)
        i = hash & mask;
        while (fonts->instance_index[i] != 0u) i = (i + 1u) & mask;
    }
    scripz__instance * const instance = &fonts->instances[slot];
    instance->font_id = font_id;
    instance->hash = hash;
    SCRIPZ_MEMCPY(instance->coords, coords, sizeof(instance->coords));
    fonts->instance_index[i] = (scripz_u16)(slot + 1u);
    return (scripz_u64)(slot + 1u) | (scripz_u64)instance->generation << 32;
}

static scripz_result scripz__flush_run(
    scripz_api * const api,
    const scripz__span * const span,
    scripz_direction paragraph_direction,
    scripz_language paragraph_language,
    kbts_font * const run_font,
    kbts_direction run_kdir,
    kbts_script run_script,
    scripz_size start, scripz_size end
)
{
    if (start == end) return scripz_ok;

    scripz__bidi_buffers * const bidi = &api->bidi;

    const scripz_fonts * const fonts = api->text->fonts;
    const scripz__font * const font = fonts->fonts.items + fonts->fonts_lookup[(scripz_u32)(scripz_ptr)run_font->UserData];
    kbts_variation variations[SCRIPZ_MAX_AXES];
    float user[HWOTF_MAX_AXES], coords[HWOTF_MAX_AXES];
    const scripz_u32 axes = scripz__font_variations(font, &span->scope, variations, user);
    scripz_u32 axis_count = 0;
    scripz_i16 run_coords[SCRIPZ_MAX_AXES] = {0};
    if (axes > 0u)
    {
        hwotf_axis axis;
        for (hwotf_u32 a = axes; a < hwotf_axis_count(&font->otf); a++)
        {
            hwotf_get_axis(&font->otf, a, &axis);
            user[a] = axis.def;
        }
        hwotf_normalize(&font->otf, user, coords);
        for (scripz_u32 a = 0; a < axes; a++)
        {
            run_coords[a] = (scripz_i16)(coords[a] * 16384.0f);
            if (run_coords[a] != 0) axis_count = axes;
        }
    }

    kbts_ShapePushFont2(api->shape_ctx, run_font, variations, (int)axes, SCRIPZ_NULL);
    kbts_ShapeBegin(api->shape_ctx, scripz__kbts_direction_from_scripz(paragraph_direction), paragraph_language);

    // we manually shape using KBTS to control the run direction specifically
    // otherwise, KBTS does implicit direction breaking, which undoes our
    // work for isolates, embeddingd, and overrides
    kbts_ShapeBeginManualRuns(api->shape_ctx);
    kbts_ShapeNextManualRun(api->shape_ctx, run_kdir, run_script);
    kbts_ShapeUtf32WithUserId(
        api->shape_ctx,
        bidi->codepoint + start,
        end - start,
        start,
        1
    );
    kbts_ShapeEndManualRuns(api->shape_ctx);
    kbts_ShapeEnd(api->shape_ctx);
    kbts_ShapePopFont(api->shape_ctx);

    kbts_run krun;
    while (kbts_ShapeRun(api->shape_ctx, &krun))
    {
        kbts_font_info2_1 info;
        info.Base.Size = sizeof(info);
        kbts_GetFontInfo2(krun.Font, &info.Base);

        const scripz__font * const run_otf = fonts->fonts.items + fonts->fonts_lookup[(scripz_u32)(scripz_ptr)krun.Font->UserData];
        const scripz__grid grid = scripz__grid_of(run_otf, &span->scope, (float)info.UnitsPerEm);
        const float scale = grid.scale;
        const float letter_spacing_x = scripz__grid_pixels(&grid, span->scope.letter_spacing_x);

        scripz_bool is_first = scripz_true;
        kbts_glyph * kglyph;
        while (kbts_GlyphIteratorNext(&krun.Glyphs, &kglyph))
        {
            kbts_shape_codepoint sc;
            kbts_ShapeGetShapeCodepoint(api->shape_ctx, kglyph->UserIdOrCodepointIndex, &sc);

            const scripz__bidi_class c = scripz__bidi_uba_class(sc.Codepoint);
            if (c == scripz__bidi_class_b || c == scripz__bidi_class_s || c >= scripz__bidi_class_bn) continue;

            if (is_first)
            {
                is_first = false;
                scripz_run_flag run_flags = 0;
                run_flags |= ((span->scope.flags & scripz__flags_underline) != 0) * scripz_run_flag_underline;
                run_flags |= ((span->scope.flags & scripz__flags_strike) != 0) * scripz_run_flag_strike;
                run_flags |= (bidi->level[sc.UserId] & 1) * scripz_run_flag_rtl;
                run_flags |= grid.on * scripz_run_flag_pixel_grid;

                const float line_gap = scripz__grid_units(&grid, (float)info.LineGap);
                const float ascent = scripz__grid_units(&grid, (float)info.Ascent);
                const float descent = -scripz__grid_units(&grid, (float)info.Descent);
                float over, under;
                scripz__line_metrics(&grid, span->scope.line_height, ascent, descent, line_gap, &over, &under);
                scripz_run run = {
                    .tag = span->scope.tag,
                    .font_id = (scripz_u32)(scripz_ptr)krun.Font->UserData,
                    .scale = scale,
                    .ascent = ascent,
                    .descent = descent,
                    .over = over,
                    .under = under,
                    .height = ascent + descent + line_gap,
                    .flags = run_flags,
                    .level = bidi->level[sc.UserId],
                    .pixel_scale = (scripz_u32)grid.k,
                    .axis_count = axis_count,
                };
                for (scripz_u32 a = 0; a < axis_count; a++) run.coords[a] = run_coords[a];
                {
                    const scripz_u64 instance = scripz__fonts_instance(api->fonts, run.font_id, run.coords);
                    run.instance_id[0] = (scripz_u32)instance;
                    run.instance_id[1] = (scripz_u32)(instance >> 32);
                }
                scripz__text_writer_begin_run(&api->writer, &run);
            }

            if (
                (bidi->break_flags[sc.UserId] & KBTS_BREAK_FLAG_GRAPHEME) &&
                api->writer.glyph != SCRIPZ_NULL
            )
            {
                api->writer.glyph->advance_x += letter_spacing_x;
            }

            SCRIPZ_TRY(scripz__text_writer_push_glyph(&api->writer, &(scripz_glyph){
                .run_id = api->writer.run_id,
                .id = kglyph->Id,
                .advance_x = scripz__grid_units(&grid, (float)kglyph->AdvanceX),
                .advance_y = scripz__grid_units(&grid, (float)kglyph->AdvanceY),
                .offset_x = scripz__grid_units(&grid, (float)kglyph->OffsetX),
                .offset_y = scripz__grid_units(&grid, (float)kglyph->OffsetY),
                // paragraph-local cluster
                .cluster = sc.UserId,
            }));
        }

        if (api->writer.glyph != SCRIPZ_NULL)
        {
            api->writer.glyph->advance_x += letter_spacing_x;
        }
    }

    return scripz_ok;
}

static scripz_result scripz__flush(scripz_api * const api)
{

    if (api->paragraph_utf8.len == 0) return scripz_ok;

    scripz__bidi_buffers * const bidi = &api->bidi;
    const scripz_direction paragraph_direction = api->spans.items[0].scope.direction;
    const scripz_direction paragraph_language = api->spans.items[0].scope.language;
    api->spans.items[api->spans.len - 1].end_byte_index = api->paragraph_utf8.len;

    // resolve bidi levels
    scripz_u8 base_level;
    scripz__bidi_resolve_utf8(
        api->paragraph_utf8.len,
        api->paragraph_utf8.items,
        paragraph_direction,
        bidi,
        &base_level
    );

    // set paragraph base cluster
    const scripz_size paragraph_cluster = api->shape_state.cluster;
    api->shape_state.cluster += bidi->codepoints_len;

    // append paragraph to text
    SCRIPZ_TRY(scripz__text_writer_begin_paragraph(
        &api->writer,
        &(scripz_paragraph){
            .base_level = base_level,
            .cluster = paragraph_cluster,
        },
        api->paragraph_utf8.len,
        api->paragraph_utf8.items,
        bidi->codepoints_len,
        bidi->codepoint,
        bidi->byte_offset,
        bidi->level,
        bidi->break_flags
    ));

    // calculate paragraph strut for minimum height/over/under
    scripz__paragraph_strut(
        api,
        &api->spans.items[0].scope,
        &api->writer.paragraph->strut_over,
        &api->writer.paragraph->strut_under
    );

    // skip paragraphs that are just '\n', '\t' or other ignorable characters
    if (api->paragraph_utf8.len == 1)
    {
        const scripz__bidi_class c = scripz__bidi_uba_class(bidi->codepoint[0]);
        if (c == scripz__bidi_class_b || c == scripz__bidi_class_s || c >= scripz__bidi_class_bn)
        {
            // (done with it: not shaped, nor kept for the next paragraph)
            api->paragraph_utf8.len = 0;
            return scripz_ok;
        }
    }

    scripz_size span_index = 0;
    scripz_size span_end = 0;
    while (
        span_index < api->spans.len &&
        span_end < bidi->codepoints_len
    )
    {
        const scripz_size span_start = span_end;

        // determine end codepoint of current span
        while (
            span_end < bidi->codepoints_len &&
            api->spans.items[span_index].end_byte_index > bidi->byte_offset[span_end]
        ) span_end++;

        const scripz__span * const span = api->spans.items + span_index;

        // synchronize the span state for shaping
        // setup the font stack, and feature stack
        SCRIPZ_TRY(scripz__sync_span(api, &api->spans.items[span_index]));

        for (scripz_size run_end = span_start; run_end < span_end;)
        {
            const scripz_size run_start = run_end;
            scripz_size grapheme_start = run_start;

            const kbts_script run_script = bidi->scripts[run_start];
            const scripz_u8 run_level = bidi->level[run_start];
            const kbts_direction run_kdir = (run_level & 1) ? KBTS_DIRECTION_RTL : KBTS_DIRECTION_LTR;

            kbts_font * run_font = SCRIPZ_NULL;
            while (
                run_start == run_end || (
                run_end < span_end &&
                bidi->level[run_end] == run_level && // break run on level change
                !(bidi->break_flags[run_end] & KBTS_BREAK_FLAG_SCRIPT) // break run on script change
            ))
            {
                scripz_size grapheme_end = grapheme_start + 1;

                while (
                    grapheme_end < span_end &&
                    !(bidi->break_flags[grapheme_end] & KBTS_BREAK_FLAG_GRAPHEME)
                ) grapheme_end++;

                kbts_font * const grapheme_font = scripz__font_for_grapheme(
                    api->font_stack.len,
                    api->font_stack.items,
                    grapheme_end - grapheme_start,
                    bidi->codepoint + grapheme_start
                );

                if (run_font == SCRIPZ_NULL) run_font = grapheme_font;
                if (run_font != grapheme_font) break; // break run on font changes
                run_end = grapheme_end;
                grapheme_start = run_end;
            }

            if (run_font != SCRIPZ_NULL)
            {
                // shape a run based on level, scripz, and font
                // NOTE: because we break on level, we are implicitly breaking on direction
                // remember, odd level = RTL, even level = LTR
                SCRIPZ_TRY(scripz__flush_run(
                    api,
                    span,
                    paragraph_direction,
                    paragraph_language,
                    run_font,
                    run_kdir,
                    run_script,
                    run_start,
                    run_end
                ));
            }
        }

        // restore font stack and feature state
        scripz__pop_span(api, span);
        span_index++;
    }

    api->paragraph_utf8.len = 0;

    return scripz_ok;
}

static scripz_result scripz__ensure_span(
    scripz_api * const api,
    const scripz__scope * const scope
)
{
    scripz_bool push_span = scripz_true;
    if (api->spans.len > 0)
    {
        scripz__span * const current_span = &api->spans.items[api->spans.len - 1];
        push_span = SCRIPZ_MEMCMP(&current_span->scope, scope, sizeof(scripz__scope)) != 0;
        current_span->end_byte_index = api->paragraph_utf8.len;
    }

    if (push_span)
    {
        scripz__feature_pair * const add_features = (scripz__feature_pair *)mems_bump_alloc(
            &api->spans_bump,
            MEMS_ALIGNOF(scripz__feature_pair),
            scope->features_len * sizeof(scripz__feature_pair)
        );

        SCRIPZ_MEMCPY(add_features, api->features.items, scope->features_len * sizeof(scripz__feature_pair));

        scripz__span * const span = scripz__spans_append(&api->spans);
        if (span == SCRIPZ_NULL) return scripz_alloc;

        *span = (scripz__span){
            .end_byte_index = api->paragraph_utf8.len,
            .scope = *scope,
            .features_len = scope->features_len,
            .features = add_features,
        };
    }

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_write(
    scripz_api * const api,
    const char * const utf8
)
{
    return scripz_write_n(api, utf8, SCRIPZ_STRLEN(utf8));
}

SCRIPZ_EXPORT scripz_result scripz_write_n(
    scripz_api * const api,
    const char * const utf8,
    const scripz_size utf8_len
)
{
    SCRIPZ_GUARD(api->text);
    SCRIPZ_ASSERT(api->state == scripz__api_state_stream);

    if (utf8_len == 0) return scripz_ok;

    scripz__scope * const scope = scripz__get_scope(api);

    if (scripz__ensure_span(api, scope) != scripz_ok) SCRIPZ_SET_ERROR(api->text, scripz_error);

    scripz_u32 start = 0, end = 0;
    while (end < utf8_len)
    {
        if (utf8[end] == '\n')
        {
            scripz_u8 * const add_bytes = scripz__u8_list_append_many(&api->paragraph_utf8, end - start + 1);
            if (add_bytes == SCRIPZ_NULL) SCRIPZ_SET_ERROR(api->text, scripz_alloc);

            // + 1 to shape the \n as well
            SCRIPZ_MEMCPY(add_bytes, utf8 + start, end - start + 1);
            if (scripz__flush(api) != scripz_ok) SCRIPZ_SET_ERROR(api->text, scripz_error);

            start = end + 1;

            // flush all spans on paragraph end and open a new one
            // if there is more content in scope
            api->spans.len = 0;
            mems_bump_reset(&api->spans_bump);
            if (start < utf8_len)
            {
                if (scripz__ensure_span(api, scope) != scripz_ok) SCRIPZ_SET_ERROR(api->text, scripz_error);
            }
        }

        end++;
    }

    if (start != end)
    {
        scripz_u8 * const add_bytes = scripz__u8_list_append_many(&api->paragraph_utf8, end - start);
        if (add_bytes == SCRIPZ_NULL) SCRIPZ_SET_ERROR(api->text, scripz_alloc);

        SCRIPZ_MEMCPY(add_bytes, utf8 + start, end - start);
    }

    return scripz_ok;
}

static const scripz_glyph * scripz__get_indexed_glyph(
    const scripz_text * const text,
    const scripz_u32 * const indices,
    const scripz_size index
)
{
    return (const scripz_glyph *)((scripz_u8 *)text->buffer + indices[index]);
}

#define SCRIPZ_FONTS_OPTIONS_DEFAULT_CAPACITY (1024 * 1024 * 4)
#define SCRIPZ_FONTS_OPTIONS_DEFAULT_NAMES_CAPACITY (1024 * 1024)
#define SCRIPZ_FONTS_OPTIONS_DEFAULT_MAX_FONTS 512
#define SCRIPZ_FONTS_OPTIONS_DEFAULT_MAX_FAMILIES 32
#define SCRIPZ_FONTS_OPTIONS_DEFAULT_MAX_INSTANCES 4096

SCRIPZ_EXPORT void scripz_fonts_options_init(scripz_fonts_options * const options)
{
    if (options->is_initialized) return;

    options->capacity = options->capacity == 0 ? SCRIPZ_FONTS_OPTIONS_DEFAULT_CAPACITY : options->capacity;
    options->names_capacity = options->names_capacity == 0 ? SCRIPZ_FONTS_OPTIONS_DEFAULT_NAMES_CAPACITY : options->names_capacity;
    options->max_fonts = options->max_fonts == 0 ? SCRIPZ_FONTS_OPTIONS_DEFAULT_MAX_FONTS : options->max_fonts;
    options->max_families = options->max_families == 0 ? SCRIPZ_FONTS_OPTIONS_DEFAULT_MAX_FAMILIES : options->max_families;
    options->max_instances = options->max_instances == 0 ? SCRIPZ_FONTS_OPTIONS_DEFAULT_MAX_INSTANCES : options->max_instances;

    options->is_initialized = scripz_true;
}

SCRIPZ_EXPORT scripz_result scripz_fonts_init(
    scripz_fonts ** const fonts,
    const scripz_fonts_options * const options,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    scripz_fonts_options options2 = options == SCRIPZ_NULL ?
        (scripz_fonts_options){0} :
        *options;

    scripz_fonts_options_init(&options2);
    if (options2.max_instances > 65535u) return scripz_error;
    // the index: a power of two, at least twice the slots
    scripz_u32 instance_index_len = 1u;
    while (instance_index_len < options2.max_instances * 2u) instance_index_len <<= 1;

    scripz_size required_fonts_size,
        required_intern_map_size;

    SCRIPZ_ENSURE(scripz__fonts_init(
        SCRIPZ_NULL,
        options2.max_fonts,
        0,
        SCRIPZ_NULL,
        &required_fonts_size
    ) == hwds_alloc);

    SCRIPZ_ENSURE(scripz__intern_map_init(
        SCRIPZ_NULL,
        options2.max_families * 2,
        options2.max_families,
        0,
        SCRIPZ_NULL,
        &required_intern_map_size
    ) == hwds_alloc);

    *required_size = 0;
    *required_size += sizeof(scripz_fonts);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += options2.capacity;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += options2.names_capacity;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_fonts_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));
    *required_size += sizeof(scripz_u32) * options2.max_fonts;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGN_DEFAULT);
    *required_size += required_intern_map_size;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz__instance));
    *required_size += sizeof(scripz__instance) * options2.max_instances;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u16));
    *required_size += sizeof(scripz_u16) * instance_index_len;

    if (buffer_len < *required_size) return scripz_alloc;

    scripz_size buffer_offset = 0;
    *fonts = (scripz_fonts *)((scripz_u8 *)buffer + buffer_offset);
    **fonts = (scripz_fonts){0};

    buffer_offset += sizeof(scripz_fonts);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_bump_init(
        &(*fonts)->arena,
        options2.capacity,
        (void *)((scripz_u8 *)buffer + buffer_offset)
    );

    buffer_offset += options2.capacity;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    mems_bump_init(
        &(*fonts)->names_arena,
        options2.names_capacity,
        (void *)((scripz_u8 *)buffer + buffer_offset)
    );

    buffer_offset += options2.names_capacity;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    SCRIPZ_ENSURE(scripz__fonts_init(
        &(*fonts)->fonts,
        options2.max_fonts,
        required_fonts_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_fonts_size
    ) == hwds_ok);

    buffer_offset += required_fonts_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));

    (*fonts)->fonts_lookup = (scripz_u32 *)((scripz_u8 *)buffer + buffer_offset);

    buffer_offset += sizeof(scripz_u32) * options2.max_fonts;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGN_DEFAULT);

    SCRIPZ_ENSURE(scripz__intern_map_init(
        &(*fonts)->intern_map,
        options2.max_families * 2,
        options2.max_families,
        required_intern_map_size,
        (void *)((scripz_u8 *)buffer + buffer_offset),
        &required_intern_map_size
    ) == hwds_ok);

    buffer_offset += required_intern_map_size;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz__instance));

    (*fonts)->instances = (scripz__instance *)((scripz_u8 *)buffer + buffer_offset);
    (*fonts)->instances_max = (scripz_u32)options2.max_instances;
    buffer_offset += sizeof(scripz__instance) * options2.max_instances;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u16));

    (*fonts)->instance_index = (scripz_u16 *)((scripz_u8 *)buffer + buffer_offset);
    (*fonts)->instance_index_mask = instance_index_len - 1u;
    SCRIPZ_MEMSET((*fonts)->instance_index, 0, sizeof(scripz_u16) * instance_index_len);
    buffer_offset += sizeof(scripz_u16) * instance_index_len;
    SCRIPZ_ASSERT(buffer_offset == *required_size);

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_fonts_init_alloc(
    scripz_fonts ** const fonts,
    const scripz_fonts_options * const options,
    const mems_allocator * const allocator
)
{
    scripz_size required_size;

    SCRIPZ_ENSURE(scripz_fonts_init(
        SCRIPZ_NULL,
        options,
        0,
        SCRIPZ_NULL,
        &required_size
    ) == scripz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);

    SCRIPZ_ENSURE(scripz_fonts_init(
        fonts,
        options,
        required_size,
        buffer,
        &required_size
    ) == scripz_ok);

    return scripz_ok;
}

SCRIPZ_EXPORT void scripz_fonts_deinit_alloc(
    scripz_fonts * const fonts,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, (void *)fonts);
}

static scripz_bool scripz__utf16be_to_utf8(
    const scripz_size src_len,
    const scripz_u8 * src,
    const scripz_size dst_len,
    scripz_u8 * dst,
    scripz_size * const required_size
)
{
    size_t out = 0;
    for (size_t i = 0; i + 1 < src_len; ) {
        const scripz_u32 u = ((scripz_u32)src[i] << 8) | src[i + 1];
        i += 2;

        scripz_u32 cp;
        if (u >= 0xD800 && u <= 0xDBFF)
        {
            if (i + 1 < src_len)
            {
                const scripz_u32 lo = ((scripz_u32)src[i] << 8) | src[i + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF)
                {
                    cp = 0x10000u + ((u - 0xD800u) << 10) + (lo - 0xDC00u);
                    i += 2;
                } else cp = 0xFFFD;
            } else cp = 0xFFFD;
        } else if (u >= 0xDC00 && u <= 0xDFFF) {
            cp = 0xFFFD;
        } else {
            cp = u;
        }

        scripz_u8 b[4];
        scripz_u8 n;

        if (cp <= 0x7F)
        {
            b[0] = cp;
            n = 1;
        }
        else if (cp <= 0x7FF)
        {
            b[0] = 0xC0|(cp >> 6);
            b[1] = 0x80|(cp & 0x3F);
            n = 2;
        }
        else if (cp <= 0xFFFF)
        {
            b[0] = 0xE0 | (cp >> 12);
            b[1] = 0x80 | ((cp >> 6) & 0x3F);
            b[2] = 0x80 | (cp & 0x3F);
            n = 3;
        }
        else
        {
            b[0] = 0xF0 | (cp >> 18);
            b[1] = 0x80 | ((cp >> 12) & 0x3F);
            b[2] = 0x80 | ((cp >> 6) & 0x3F);
            b[3] = 0x80 | (cp & 0x3F);
            n = 4;
        }

        for (int j = 0; j < n; j++)
        {
            if (out + (scripz_size)j < dst_len) dst[out + j] = (char)b[j];
        }

        out += n;
    }

    if (required_size != SCRIPZ_NULL) *required_size = out;
    if (dst_len < *required_size) return scripz_false;

    return scripz_true;
}

static const char * scripz__extract_family_name(
    const hwotf_font * const font,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    // typographic family (16), else family (1): Windows Unicode English, then Mac Roman English
    const hwotf_u8 * family = SCRIPZ_NULL;
    hwotf_u32 family_len = 0;
    if (
        hwotf_font_name(font, 16, 3, 1, 0x409, &family, &family_len) == hwotf_ok ||
        hwotf_font_name(font, 1, 3, 1, 0x409, &family, &family_len) == hwotf_ok
    )
    {
        if (family_len > buffer_len) {
            if (required_size) *required_size = family_len;
            return SCRIPZ_NULL;
        }

        if (scripz__utf16be_to_utf8(
            family_len,
            (scripz_u8 *)family,
            buffer_len,
            (scripz_u8 *)buffer,
            required_size
        ))
        {
            return buffer;
        }
    }
    else if (
        hwotf_font_name(font, 16, 1, 0, 0, &family, &family_len) == hwotf_ok ||
        hwotf_font_name(font, 1, 1, 0, 0, &family, &family_len) == hwotf_ok
    )
    {
        *required_size = (scripz_size)family_len;
        return (const char *)family;
    }

    *required_size = 0;
    return (const char *)buffer;
}

static scripz_u32 scripz__weight_from_kbts(const kbts_font_weight weight)
{
    switch (weight)
    {
        case KBTS_FONT_WEIGHT_THIN: return 100;
        case KBTS_FONT_WEIGHT_EXTRA_LIGHT: return 200;
        case KBTS_FONT_WEIGHT_LIGHT: return 300;
        case KBTS_FONT_WEIGHT_NORMAL: return 400;
        case KBTS_FONT_WEIGHT_MEDIUM: return 500;
        case KBTS_FONT_WEIGHT_SEMI_BOLD: return 600;
        case KBTS_FONT_WEIGHT_BOLD: return 700;
        case KBTS_FONT_WEIGHT_EXTRA_BOLD: return 800;
        case KBTS_FONT_WEIGHT_BLACK: return 900;
        default: return SCRIPZ_NORMAL_FONT_WEIGHT;
    }
}

static int scripz__fonts_qsort_compare(const void * a, const void * b)
{
    const scripz__font * const a_font = (const scripz__font *)a;
    const scripz__font * const b_font = (const scripz__font *)b;

    if (a_font->family < b_font->family) return -1;
    else if (a_font->family > b_font->family) return 1;
    else if (a_font->italic < b_font->italic) return -1;
    else if (a_font->italic > b_font->italic) return 1;
    else if (a_font->weight < b_font->weight) return -1;
    else if (a_font->weight > b_font->weight) return 1;
    else if (a_font->id < b_font->id) return -1;
    else if (a_font->id > b_font->id) return 1;
    else return 0;
}

static void scripz__fonts_sort(scripz_fonts * const fonts)
{
    SCRIPZ_QSORT(fonts->fonts.items, fonts->fonts.len, sizeof(scripz__font), scripz__fonts_qsort_compare);

    for (scripz_u32 i = 0; i < fonts->fonts.len; i++)
    {
        fonts->fonts_lookup[fonts->fonts.items[i].id] = i;
    }
}

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font(
    scripz_fonts * const fonts,
    const scripz_size ttf_len,
    const void * const ttf
)
{
    return scripz_fonts_add_font_as(fonts, ttf_len, ttf, SCRIPZ_NULL);
}

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font_as(
    scripz_fonts * const fonts,
    const scripz_size ttf_len,
    const void * const ttf,
    const char * const family
)
{
    static scripz_u8 FAMILY_NAME[1024];
    scripz_result result = scripz_ok;
    const scripz__fonts old_fonts = fonts->fonts;
    const mems_bump old_arena = fonts->arena;

    void * const ttf_copy = mems_bump_alloc(&fonts->arena, MEMS_ALIGN_DEFAULT, ttf_len);
    if (ttf_copy == SCRIPZ_NULL)
    {
        result = scripz_alloc;
        goto fail;
    }
    SCRIPZ_MEMCPY(ttf_copy, ttf, ttf_len);

    int fonts_len = kbts_FontCount(ttf_copy, (int)ttf_len);

    if (fonts_len <= 0)
    {
        result = scripz_error;
        goto fail;
    }

    for (int i = 0; i < fonts_len; i++)
    {
        // place blob for individual faces here
        scripz__font * const font = scripz__fonts_append(&fonts->fonts);
        if (font == SCRIPZ_NULL)
        {
            result = scripz_alloc;
            goto fail;
        }
        // kbts_LoadFont expects a zeroed font
        *font = (scripz__font){0};

        if (hwotf_font_init(&font->otf, ttf_copy, ttf_len, (hwotf_u32)i) != hwotf_ok)
        {
            result = scripz_error;
            goto fail;
        }
        scripz_size family_name_len = family != SCRIPZ_NULL ? (scripz_size)SCRIPZ_STRLEN(family) : 0;
        const char * const family_name = family != SCRIPZ_NULL ? family :
            scripz__extract_family_name(&font->otf, 1023, FAMILY_NAME, &family_name_len);
        if (family_name == SCRIPZ_NULL || family_name_len == 0)
        {
            fonts->fonts.len--;
            continue;
        }

        kbts_load_font_state state = {0};
        int required_scratch_size, required_output_size;
        kbts_load_font_error err = kbts_LoadFont(
            &font->font,
            &state,
            ttf_copy, (int)ttf_len,
            i,
            &required_scratch_size,
            &required_output_size
        );

        if (err == KBTS_LOAD_FONT_ERROR_NEED_TO_CREATE_BLOB)
        {
            void * const output_buffer = mems_bump_alloc(&fonts->arena, MEMS_ALIGN_DEFAULT, required_output_size);
            if (output_buffer == SCRIPZ_NULL)
            {
                result = scripz_alloc;
                goto fail;
            }
            void * const scratch_buffer = mems_bump_alloc(&fonts->arena, MEMS_ALIGN_DEFAULT, required_scratch_size);
            if (scratch_buffer == SCRIPZ_NULL)
            {
                result = scripz_alloc;
                goto fail;
            }

            err = kbts_PlaceBlob(&font->font, &state, scratch_buffer, output_buffer);

            if (err != KBTS_LOAD_FONT_ERROR_NONE)
            {
                result = scripz_error;
                goto fail;
            }
            else
            {
                mems_bump_rewind(&fonts->arena, output_buffer, required_output_size);
            }
        }
        else if (err != KBTS_LOAD_FONT_ERROR_NONE)
        {
            result = scripz_error;
            goto fail;
        }

        if (!kbts_FontIsValid(&font->font))
        {
            result = scripz_error;
            goto fail;
        }

        kbts_font_info2_1 kinfo;
        kinfo.Base.Size = sizeof(kinfo);
        kbts_GetFontInfo2(&font->font, &kinfo.Base);

        scripz__intern_map_gop_result gop = {0};
        if (scripz__intern_map_get_or_put(
            &fonts->intern_map,
            (scripz__string){
                .data = family_name,
                .length = family_name_len,
            },
            &gop
        ) != hwds_ok)
        {
            result = scripz_alloc;
            goto fail;
        }

        if (!gop.found_existing)
        {
            char * const interned_family = (char *)mems_bump_alloc(
                &fonts->names_arena,
                MEMS_ALIGNOF(scripz_u8),
                family_name_len + 1
            );
            if (interned_family == SCRIPZ_NULL)
            {
                result = scripz_alloc;
                goto fail;
            }

            SCRIPZ_STRNCPY(interned_family, family_name, family_name_len);
            interned_family[family_name_len] = 0;

            *gop.key = (scripz__string){
                .data = interned_family,
                .length = family_name_len,
            };
            *gop.value = fonts->intern_index++;
        }

        font->ttf = ttf_copy;
        font->ttf_len = ttf_len;
        font->font_index = (scripz_size)i;
        font->id = (scripz_u32)(fonts->fonts.len - 1);
        font->family = *gop.value;
        font->italic = (kinfo.Base.StyleFlags & KBTS_FONT_STYLE_FLAG_ITALIC) != 0;
        font->weight = scripz__weight_from_kbts(kinfo.Base.Weight);
        font->weight_min = font->weight;
        font->weight_max = font->weight;
        for (hwotf_u32 a = 0; a < hwotf_axis_count(&font->otf) && a < SCRIPZ_MAX_AXES; a++)
        {
            hwotf_axis axis;
            hwotf_get_axis(&font->otf, a, &axis);
            if (axis.tag != HWOTF_TAG('w', 'g', 'h', 't')) continue;
            // wght is 1 to 1000; clamped against malformed fonts
            font->weight = (scripz_u32)(SCRIPZ_MIN(SCRIPZ_MAX(axis.def, 1.0f), 1000.0f) + 0.5f);
            font->weight_min = (scripz_u32)(SCRIPZ_MIN(SCRIPZ_MAX(axis.min, 1.0f), 1000.0f) + 0.5f);
            font->weight_max = (scripz_u32)(SCRIPZ_MIN(SCRIPZ_MAX(axis.max, 1.0f), 1000.0f) + 0.5f);
        }
        font->units_per_em = kinfo.UnitsPerEm;
        font->font.UserData = (void *)(scripz_ptr)font->id;

        if (fonts->default_family == SCRIPZ_UNKNOWN_FAMILY) fonts->default_family = font->family;

        if (kinfo.Ascent < 0 || kinfo.Descent > 0)
        {
            result = scripz_error;
            goto fail;
        }
        font->ascent = kinfo.Ascent;
        font->descent = -kinfo.Descent;
        font->line_gap = kinfo.LineGap;
        font->pixel_size = scripz__font_pixel_size(&font->otf, font->units_per_em, 0.0f);
    }

    fonts->epoch++;
    scripz__fonts_sort(fonts);

    return scripz_ok;

    fail:
    {
        fonts->fonts = old_fonts;
        fonts->arena = old_arena;
        return result;
    }
}

#ifndef SCRIPZ_NO_CRT

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font_file(
    scripz_fonts * const fonts,
    const char * const file_path,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    FILE * f = fopen(file_path, "rb");
    if (f == SCRIPZ_NULL) return scripz_error;

    fseek(f, 0, SEEK_END);
    const size_t len = ftell(f);
    *required_size = len;
    fseek(f, 0, SEEK_SET);

    if (buffer_len < *required_size)
    {
        fclose(f);
        return scripz_alloc;
    }

    if (fread(buffer, 1, len, f) != len)
    {
        fclose(f);
        return scripz_alloc;
    }

    return scripz_fonts_add_font(
        fonts,
        len,
        buffer
    );

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_fonts_add_font_file_alloc(
    scripz_fonts * const fonts,
    const char * const file_path,
    const mems_allocator * const allocator
)
{
    scripz_size required_size;

    SCRIPZ_ENSURE(scripz_fonts_add_font_file(
        SCRIPZ_NULL,
        file_path,
        0,
        SCRIPZ_NULL,
        &required_size
    ) == scripz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == SCRIPZ_NULL) return scripz_alloc;

    SCRIPZ_ENSURE(scripz_fonts_add_font_file(
        fonts,
        file_path,
        required_size,
        buffer,
        &required_size
    ) == scripz_ok);

    mems_allocator_free(allocator, buffer);

    return scripz_ok;
}

#endif

SCRIPZ_EXPORT scripz_result scripz_fonts_set_default_family(
    scripz_fonts * const fonts,
    const char * const family
)
{
    scripz_u32 * const get_family = scripz__intern_map_get(&fonts->intern_map, (scripz__string){
        .data = family,
        .length = SCRIPZ_STRLEN(family),
    });

    if (get_family == SCRIPZ_NULL) return scripz_error;
    fonts->default_family = *get_family;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_fonts_get_font_ttf(
    const scripz_fonts * const fonts,
    const scripz_u32 font_id,
    void ** const ttf,
    scripz_size * const ttf_len
)
{
    scripz__font * const font = fonts->fonts.items + fonts->fonts_lookup[font_id];
    *ttf = font->ttf;
    *ttf_len = font->ttf_len;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_fonts_get_font_otf(
    const scripz_fonts * const fonts,
    const scripz_u32 font_id,
    hwotf_font ** const otf
)
{
    scripz__font * const font = fonts->fonts.items + fonts->fonts_lookup[font_id];
    *otf = &font->otf;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_fonts_get_font_kbts(
    const scripz_fonts * const fonts,
    const scripz_u32 font_id,
    kbts_font ** const font
)
{
    scripz__font * const _font = fonts->fonts.items + fonts->fonts_lookup[font_id];
    *font = &_font->font;

    return scripz_ok;
}

static int scripz__fonts_lower_bound_compare(
    const scripz__font_key * const key,
    const scripz__font * const font
)
{
    if (key->family < font->family) return -1;
    else if (key->family > font->family) return 1;
    else if (key->italic < font->italic) return -1;
    else if (key->italic > font->italic) return 1;
    else if (key->weight < font->weight) return -1;
    else if (key->weight > font->weight) return 1;
    else return 0;
}

static scripz_size scripz__fonts_lower_bound(
    const scripz_fonts * const fonts,
    const scripz__font_key * const key
)
{
    scripz_size lo = 0, hi = fonts->fonts.len;
    while (lo < hi)
    {
        const scripz_size mid = lo + (hi - lo) / 2;
        if (scripz__fonts_lower_bound_compare(key, fonts->fonts.items + mid) > 0)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }

    return lo;
}

static scripz__font * scripz__fonts_closest_weight(
    const scripz_fonts * const fonts,
    const scripz__font_key * const key
)
{
    scripz__font_key first = *key;
    first.weight = 0;
    for (scripz_size i = scripz__fonts_lower_bound(fonts, &first); i < fonts->fonts.len; i++)
    {
        scripz__font * const font = fonts->fonts.items + i;
        if (font->family != key->family || font->italic != key->italic) break;
        if (font->weight_min < font->weight_max && key->weight >= font->weight_min && key->weight <= font->weight_max) return font;
    }

    scripz_size index = scripz__fonts_lower_bound(fonts, key);
    scripz__font * hi = (
        index < fonts->fonts.len &&
        fonts->fonts.items[index].family == key->family &&
        fonts->fonts.items[index].italic == key->italic
    ) ?
        fonts->fonts.items + index : SCRIPZ_NULL;
    scripz__font * lo = (
        index > 0 &&
        fonts->fonts.items[index - 1].family == key->family &&
        fonts->fonts.items[index - 1].italic == key->italic
    ) ?
        fonts->fonts.items + index - 1 : SCRIPZ_NULL;

    if (!hi) return lo;
    if (!lo) return hi;

    if (hi->weight == key->weight) return hi;
    if (key->weight < 400) return lo;
    if (key->weight > 500) return hi;
    return (hi->weight <= 500) ? hi : lo;
}

static scripz__font * scripz__fonts_lookup(
    const scripz_fonts * const fonts,
    const scripz__font_key * const key,
    scripz_size * const fonts_len
)
{
    *fonts_len = 0;
    scripz__font * font = scripz__fonts_closest_weight(fonts, key);
    if (!font && key->italic)
    {
        scripz__font_key key2 = *key;
        key2.italic = scripz_false;
        font = scripz__fonts_closest_weight(fonts, &key2);
    }

    if (font == SCRIPZ_NULL) return SCRIPZ_NULL;

    const scripz__font * cur;
    scripz_size start = (scripz_size)(font - fonts->fonts.items);
    while (
        start > 0 &&
        (cur = (fonts->fonts.items + start - 1)) &&
        cur->family == font->family &&
        cur->weight == font->weight &&
        cur->italic == font->italic
    ) start--;

    scripz_size end = (scripz_size)(font - fonts->fonts.items) + 1;
    while (
        end < fonts->fonts.len &&
        (cur = (fonts->fonts.items + end)) &&
        cur->family == font->family &&
        cur->weight == font->weight &&
        cur->italic == font->italic
    ) end++;

    *fonts_len = end - start;

    return fonts->fonts.items + start;
}

SCRIPZ_EXPORT scripz_result scripz_text_init(
    scripz_text ** const text,
    const scripz_size capacity,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    *required_size = 0;
    *required_size += sizeof(scripz_text);
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_run));
    *required_size += capacity;
    *required_size = MEMS_ALIGN_FORWARD(*required_size, MEMS_ALIGNOF(scripz_u32));

    if (buffer_len < *required_size) return scripz_alloc;

    scripz_size buffer_offset = 0;
    *text = (scripz_text *)((scripz_u8 *)buffer + buffer_offset);
    **text = (scripz_text){0};

    buffer_offset += sizeof(scripz_text);
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_run));

    (*text)->buffer_len = buffer_len - buffer_offset;
    (*text)->buffer = (void *)((scripz_u8 *)buffer + buffer_offset);

    buffer_offset += capacity;
    buffer_offset = MEMS_ALIGN_FORWARD(buffer_offset, MEMS_ALIGNOF(scripz_u32));
    SCRIPZ_ASSERT(buffer_offset == *required_size);

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_text_init_alloc(
    scripz_text ** const text,
    const scripz_size capacity,
    const mems_allocator * const allocator
)
{
    scripz_size required_size;

    SCRIPZ_ENSURE(scripz_text_init(
        SCRIPZ_NULL,
        capacity,
        0,
        SCRIPZ_NULL,
        &required_size
    ) == scripz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == SCRIPZ_NULL) return scripz_alloc;

    SCRIPZ_ENSURE(scripz_text_init(
        text,
        capacity,
        required_size,
        buffer,
        &required_size
    ) == scripz_ok);

    return scripz_ok;
}

SCRIPZ_EXPORT void scripz_text_deinit_alloc(
    scripz_text * const text,
    const mems_allocator * const allocator
)
{
    mems_allocator_free(allocator, (void *)text);
}

SCRIPZ_EXPORT void scripz_text_reset(scripz_text * const text)
{
    text->len = 0;
    text->paragraphs_len = 0;
    text->runs_len = 0;
    text->segments_len = 0;
    text->lines_len = 0;
    text->glyphs_len = 0;
    text->width = text->height = 0.0f;
}

SCRIPZ_EXPORT void * scripz_text_get_userdata(scripz_text * const text)
{
    return text->userdata;
}

SCRIPZ_EXPORT void scripz_text_set_userdata(scripz_text * const text, void * const userdata)
{
    text->userdata = userdata;
}

static void scripz__reverse_u32_array(
    const scripz_size len,
    scripz_u32 * const arr
)
{
    for (scripz_size i = 0; i < len / 2; i++)
    {
        const scripz_u32 tmp = arr[i];
        arr[i] = arr[len - i - 1];
        arr[len - i - 1] = tmp;
    }
}

static void scripz__bidi_l2_reorder(
    scripz_u32 * const indices,
    scripz_u8 * const levels,
    const scripz_size len
)
{
    if (len < 2) return;

    scripz_u8 max_level = 0;
    scripz_u8 min_level = (scripz_u8)-1;

    for (scripz_size i = 0; i < len; i++)
    {
        if (levels[i] > max_level) max_level = levels[i];
        if (levels[i] < min_level) min_level = levels[i];
    }

    for (scripz_u8 level = max_level; level >= (min_level | 1u); level--)
    {
        scripz_size i = 0;
        while (i < len)
        {
            if (levels[i] >= level)
            {
                scripz_size b = i + 1;
                while (b < len && levels[b] >= level) b++;
                for (scripz_size lo = i, hi = b; lo < hi; lo++)
                {
                    hi--;
                    const scripz_u32 tmp_index = indices[lo];
                    indices[lo] = indices[hi];
                    indices[hi] = tmp_index;

                    const scripz_u8 tmp_level = levels[lo];
                    levels[lo] = levels[hi];
                    levels[hi] = tmp_level;
                }
                i = b;
            }
            else
            {
                i++;
            }
        }
    }
}

static void scripz__reorder_segment_visual(
    const scripz_text * const text,
    const scripz_u8 * const levels,
    scripz_u32 * const indices,
    scripz_u8 * const line_levels,
    const scripz_size start,
    const scripz_size end
)
{
    if (end < start + 2) return;
    for (scripz_size i = start; i < end; i++)
    {
        line_levels[i - start] = levels[scripz__get_indexed_glyph(text, indices, i)->cluster];
    }

    scripz__bidi_l2_reorder(indices + start, line_levels, end - start);
}

// a glyph's box in font units, varied with its run (the default instance's if the glyph
// needs more than the stack buffer)
static hwotf_box scripz__glyph_box(const scripz_fonts * const fonts, const scripz_run * const run, const scripz_u32 glyph)
{
    const hwotf_font * const otf = &fonts->fonts.items[fonts->fonts_lookup[run->font_id]].otf;
    hwotf_box box = {0};
    if (run->axis_count > 0u)
    {
        double buffer[2048];
        float coords[HWOTF_MAX_AXES] = {0};
        for (scripz_u32 a = 0; a < run->axis_count; a++) coords[a] = (float)run->coords[a] / 16384.0f;
        if (hwotf_glyph_box(otf, coords, glyph, sizeof(buffer), buffer, SCRIPZ_NULL, &box) == hwotf_ok) return box;
    }
    hwotf_glyph_box(otf, SCRIPZ_NULL, glyph, 0, SCRIPZ_NULL, SCRIPZ_NULL, &box);
    // no outline (a bitmap font's glyph): its bitmap's box, from the strike
    // for the run's size (else the first), in font units
    if (box.x1 <= box.x0 && hwotf_strike_count(otf) > 0u)
    {
        const float em = (float)otf->units_per_em;
        hwotf_u32 k = 0;
        hwotf_i32 s = hwotf_find_strike(otf, (hwotf_u32)(run->scale * em + 0.5f), &k);
        if (s < 0) s = 0;
        hwotf_strike strike;
        hwotf_glyph_bitmap b;
        if (hwotf_get_strike(otf, (hwotf_u32)s, &strike) == hwotf_ok && strike.ppem_x > 0u &&
            hwotf_get_glyph_bitmap(otf, (hwotf_u32)s, glyph, &b) == hwotf_ok && b.width > 0u)
        {
            const float u = em / (float)strike.ppem_x;
            box = (hwotf_box){
                (float)b.bearing_x * u, (float)(b.bearing_y - (hwotf_i32)b.height) * u,
                (float)(b.bearing_x + (hwotf_i32)b.width) * u, (float)b.bearing_y * u,
            };
        }
    }
    return box;
}

static void scripz__flow_finish_segment(
    const scripz_text * const text,
    scripz_segment * const segment,
    const scripz_u8 * const levels,
    const scripz_break_flag * const breaks,
    scripz_u32 * const indices,
    const scripz_size start,
    const scripz_size end,
    const scripz_u8 base_level
)
{
    segment->leading = 0.0f;
    segment->trailing = 0.0f;
    if (end <= start) return;
    if (scripz_text_get_run(text, scripz__get_indexed_glyph(text, indices, start)->run_id)->flags & scripz_run_flag_pixel_grid)
    {
        segment->flags |= scripz_segment_flag_pixel_grid;
    }

    scripz_size t = 0;
    while (
        end - t > start &&
        (breaks[scripz__get_indexed_glyph(text, indices, end - t - 1)->cluster] & scripz_break_flag_is_whitespace)
    ) t++;
    const scripz_size content_end = end - t;

    scripz__reorder_segment_visual(
        text,
        levels,
        indices,
        (scripz_u8 *)text->buffer + text->scratch_levels_offset,
        start,
        content_end
    );

    if ((base_level & 1) && t > 0 && content_end > start)
    {
        scripz__reverse_u32_array(content_end - start, indices + start);
        scripz__reverse_u32_array(end - content_end, indices + content_end);
        scripz__reverse_u32_array(end - start, indices + start);
    }

    scripz_size cluster_start = start;
    while (
        cluster_start < end &&
        (breaks[scripz__get_indexed_glyph(text, indices, cluster_start)->cluster] & scripz_break_flag_is_whitespace)
    ) cluster_start++;

    scripz_size cluster_end = end;
    while (
        cluster_end > cluster_start &&
        (breaks[scripz__get_indexed_glyph(text, indices, cluster_end - 1)->cluster] & scripz_break_flag_is_whitespace)
    ) cluster_end--;

    if (cluster_start >= cluster_end)
    {
        segment->leading = segment->width;
        segment->trailing = 0.0f;
        return;
    }

    float leading_whitespace = 0.0f;
    for (scripz_size i = start; i < cluster_start; i++)
    {
        const scripz_glyph * const glyph = scripz__get_indexed_glyph(text, indices, i);
        leading_whitespace += glyph->advance_x;
    }

    const scripz_glyph * const left = scripz__get_indexed_glyph(text, indices, cluster_start);
    const scripz_run * const left_run = scripz_text_get_run(text, left->run_id);
    const hwotf_box left_box = scripz__glyph_box(text->fonts, left_run, left->id);
    segment->leading_margin = left->offset_x + scripz__run_pixels(left_run, left_box.x0 * left_run->scale);
    segment->leading = leading_whitespace + segment->leading_margin;

    float trailing_whitespace = 0.0f;
    for (scripz_size i = cluster_end; i < end; i++)
    {
        const scripz_glyph * const glyph = scripz__get_indexed_glyph(text, indices, i);
        trailing_whitespace += glyph->advance_x;
    }

    const scripz_glyph * const right = scripz__get_indexed_glyph(text, indices, cluster_end - 1);
    const scripz_run * const right_run = scripz_text_get_run(text, right->run_id);
    const hwotf_box right_box = scripz__glyph_box(text->fonts, right_run, right->id);
    segment->trailing_margin = right->advance_x - right->offset_x - scripz__run_pixels(right_run, right_box.x1 * right_run->scale);
    segment->trailing = trailing_whitespace + segment->trailing_margin;

    if (segment->x1 == SCRIPZ_UNBOUNDED_WIDTH)
    {
        segment->x1 = segment->x0 + segment->width;
    }
}

SCRIPZ_EXPORT scripz_result scripz_text_flow(
    scripz_text * const text,
    const float width
)
{
    return scripz_text_flow2(text, width, SCRIPZ_NULL);
}

typedef struct scripz__flow
{
    scripz_size rects_len;
    const scripz_rect * rects;
    scripz_size active_len;
    scripz_u32 * active;
    scripz_size cursor;
} scripz__flow;

static void scripz__flow_advance(
    scripz__flow * const flow,
    const float y0, const float y1
)
{
    while (
        flow->cursor < flow->rects_len &&
        flow->rects[flow->cursor].y0 < y1
    ) flow->active[flow->active_len++] = (scripz_u32)flow->cursor++;

    scripz_size j = 0;
    for (scripz_size i = 0; i < flow->active_len; i++)
    {
        if (flow->rects[flow->active[i]].y1 > y0) flow->active[j++] = flow->active[i];
    }

    flow->active_len = j;
}

typedef struct scripz__flow_segments
{
    scripz_size len;
    scripz_size index;
    float * segments_x0;
    float * segments_x1;
    scripz_bool rtl;
    float next_y;
} scripz__flow_segments;

static scripz_size scripz__flow_segments_index(
    const scripz__flow_segments * const segments
)
{
    return segments->rtl ? (segments->len - 1 - segments->index) : segments->index;
}

static float scripz__flow_segments_width(
    const scripz__flow_segments * const segments
)
{
    const scripz_size i = scripz__flow_segments_index(segments);
    return segments->segments_x1[i] - segments->segments_x0[i];
}

static void scripz__flow_build_segments(
    scripz__flow * const flow,
    const scripz_text * const text,
    scripz__flow_segments * const segments,
    const float y0, const float y1,
    const float container_width,
    const scripz_bool rtl
)
{
    scripz__flow_advance(flow, y0, y1);

    segments->len = 0;
    segments->index = 0;
    segments->rtl = rtl;
    segments->next_y = SCRIPZ_UNBOUNDED_WIDTH;
    segments->segments_x0 = (float *)((mems_ptr)text->buffer + text->segment_x0_offset);
    segments->segments_x1 = (float *)((mems_ptr)text->buffer + text->segment_x1_offset);

    // sort by x0 ascending
    for (scripz_size i = 1; i < flow->active_len; i++)
    {
        const scripz_u32 v = flow->active[i];
        const float vx = flow->rects[v].x0;
        scripz_size j = i;
        while (j > 0 && flow->rects[flow->active[j - 1]].x0 > vx)
        {
            flow->active[j] = flow->active[j - 1];
            j--;
        }
        flow->active[j] = v;
    }

    float cursor_x = 0.0f;
    for (scripz_size i = 0; i < flow->active_len; i++)
    {
        const scripz_rect * const rect = &flow->rects[flow->active[i]];

        if (rect->y0 >= y1 || rect->y1 <= y0) continue;

        const float x0 = SCRIPZ_MAX(rect->x0, 0.0f);
        const float x1 = SCRIPZ_MIN(rect->x1, container_width);
        if (x1 <= x0) continue;

        segments->next_y = SCRIPZ_MIN(segments->next_y, rect->y1);

        if (x0 > cursor_x)
        {
            segments->segments_x0[segments->len] = cursor_x;
            segments->segments_x1[segments->len] = x0;
            segments->len++;
        }

        if (x1 > cursor_x) cursor_x = x1;
    }

    if (cursor_x < container_width)
    {
        segments->segments_x0[segments->len] = cursor_x;
        segments->segments_x1[segments->len] = container_width;
        segments->len++;
    }
}

typedef struct scripz__flow_band
{
    float y;
    float over, under;
    scripz_size first;
    scripz_bool is_open;
} scripz__flow_band;

static void scripz__flow_band_open(
    scripz__flow * const flow,
    scripz__flow_segments * const segments,
    scripz__flow_band * const band,
    const scripz_text * const text,
    const float probe_height,
    const float container_width,
    const scripz_bool rtl
)
{
    while (1)
    {
        scripz__flow_build_segments(
            flow,
            text,
            segments,
            band->y,
            band->y + probe_height,
            container_width,
            rtl
        );
        if (segments->len > 0) break;

        band->y = segments->next_y;
    }

    band->over = 0.0f;
    band->under = 0.0f;
    band->first = text->segments_len;
    band->is_open = scripz_true;
}

static void scripz__flow_band_close(
    scripz__flow_band * const band,
    scripz_text * const text
)
{
    if (!band->is_open) return;

    scripz_segment * const segments = (scripz_segment *)(
        (mems_ptr)text->buffer + text->segments_offset
    );

    const float height = band->over + band->under;
    for (scripz_size i = band->first; i < text->segments_len; i++)
    {
        segments[i].y = band->y + band->over;
        segments[i].over = band->over;
        segments[i].under = band->under;
        segments[i].height = height;
    }

    band->y += height;
    band->is_open = scripz_false;
}

static scripz_result scripz__flow_push(
    scripz__text_writer * const writer,
    const scripz__flow_segments * const segments,
    scripz__flow_band * const band,
    const scripz_u32 paragraph_id,
    const scripz_u8 * const levels,
    const scripz_break_flag * const breaks,
    scripz_u32 * const indices,
    const scripz_size start,
    const scripz_size end,
    const scripz_u8 base_level,
    const float width,
    const float over,
    const float under
)
{
    const scripz_size i = scripz__flow_segments_index(segments);

    const scripz_segment_flag flags = (writer->text->segments_len == band->first) ?
        scripz_segment_flag_line :
        0;
    scripz_segment segment = (scripz_segment){
        .paragraph_id = paragraph_id,
        .end_glyph = (scripz_u32)end,
        .flags = flags,
        .x0 = segments->segments_x0[i],
        .x1 = segments->segments_x1[i],
        .width = width,
        .over = over,
        .under = under,
        .height = over + under,
    };

    scripz__flow_finish_segment(
        writer->text,
        &segment,
        levels,
        breaks,
        indices,
        start,
        end,
        base_level
    );

    band->over = SCRIPZ_MAX(band->over, over);
    band->under = SCRIPZ_MAX(band->under, under);

    SCRIPZ_TRY(scripz__text_writer_push_segment(writer, &segment));

    return scripz_ok;
}

static scripz_result scripz__text_flow(
    scripz_text * text,
    float width,
    const scripz_flow_options * options
)
{
    const scripz_flow_options options2 = options == SCRIPZ_NULL ? (scripz_flow_options){0} : *options;

    scripz_u32 * indices;
    scripz__text_writer writer;
    scripz__text_writer_init(&writer, text);
    // (out of room: scripz_alloc, as the rest of a flow says it)
    const scripz_result begun = scripz__text_writer_begin_flow(&writer, &options2, &indices);
    if (begun != scripz_ok) SCRIPZ_SET_ERROR(text, begun);

    const float container_width = width <= 0.0f ? SCRIPZ_UNBOUNDED_WIDTH : width;

    scripz__flow flow = (scripz__flow){
        .rects_len = text->rects_len,
        .rects = (const scripz_rect *)((mems_ptr)text->buffer + text->rects_offset),
        .active = (scripz_u32 *)((mems_ptr)text->buffer + text->active_rects_offset),
    };
    scripz__flow_segments segments = (scripz__flow_segments){0};
    scripz__flow_band band = (scripz__flow_band){0};

    scripz__iter iter;
    scripz__iter_init(&iter, text);

    scripz_size pos = 0;
    const scripz_paragraph * paragraph;
    const scripz_run * run;
    scripz_size glyphs_len;
    const scripz_glyph * glyphs;

    scripz_u32 _paragraph_id = 0;
    while (scripz__iter_next_paragraph(&iter, &paragraph))
    {
        const scripz_u32 paragraph_id = _paragraph_id++;
        const scripz_u8 * const levels = scripz_paragraph_get_levels(paragraph);
        const scripz_break_flag * const breaks = scripz_paragraph_get_breaks(paragraph);

        scripz_size line_start = pos;

        float segment_width = 0.0f, line_over = 0.0f, line_under = 0.0f;
        float tail_width = 0.0f, tail_over = 0.0f, tail_under = 0.0f;
        float snap_width = 0.0f, snap_over = 0.0f, snap_under = 0.0f;

        const scripz_bool paragraph_rtl = (paragraph->base_level & 1) != 0;
        const float probe_height = paragraph->strut_over + paragraph->strut_under;

        // opening a new band means finding the first y that has room
        // from the current iteration y
        scripz__flow_band_open(
            &flow,
            &segments,
            &band,
            text,
            probe_height,
            container_width,
            paragraph_rtl
        );
        float available = scripz__flow_segments_width(&segments);

        scripz_size last_break = (scripz_size)-1;
        scripz_bool paragraph_pushed_line = false;

        while (scripz__iter_next_run(&iter, &run))
        {
            const scripz_bool rtl = (run->flags & scripz_run_flag_rtl) != 0;
            if (!scripz__iter_next_all_glyphs(&iter, &glyphs_len, &glyphs)) continue;

            scripz_size i = 0;
            while (i < glyphs_len)
            {
                const scripz_size byte_cluster_start = i;
                const scripz_glyph * const first_glyph = rtl ? (glyphs + glyphs_len - i - 1) : glyphs + i;
                const scripz_u32 first_cluster = first_glyph->cluster;
                float byte_cluster_advance = 0.0f;
                scripz_break_flag byte_cluster_flags = 0;

                // coalesce glyphs by source byte offset
                while (i < glyphs_len)
                {
                    const scripz_glyph * const glyph = rtl ? (glyphs + glyphs_len - i - 1) : glyphs + i;
                    if (glyph->cluster != first_cluster) break;
                    byte_cluster_advance += glyph->advance_x;
                    byte_cluster_flags |= breaks[glyph->cluster];
                    i++;
                }

                const scripz_bool hard = (byte_cluster_flags & scripz_break_flag_hard_break) != 0;
                const scripz_bool soft = (byte_cluster_flags & scripz_break_flag_soft_break) != 0;

                // skip segments until there is space for the cluster
                while (
                    pos == line_start &&
                    byte_cluster_advance > available &&
                    segments.index + 1 < segments.len
                )
                {
                    segments.index++;
                    available = scripz__flow_segments_width(&segments);
                }

                if (hard && pos > line_start)
                {
                    // hard line break, stop placing clusters in segments at this band
                    // and move to the next band

                    const float over = SCRIPZ_MAX(line_over, paragraph->strut_over);
                    const float under = SCRIPZ_MAX(line_under, paragraph->strut_under);

                    SCRIPZ_TRY(scripz__flow_push(
                        &writer,
                        &segments,
                        &band,
                        paragraph_id,
                        levels,
                        breaks,
                        indices,
                        line_start,
                        pos,
                        paragraph->base_level,
                        segment_width,
                        over,
                        under
                    ));
                    paragraph_pushed_line = scripz_true;

                    // hard break means we move to the next band
                    scripz__flow_band_close(&band, text);
                    scripz__flow_band_open(
                        &flow,
                        &segments,
                        &band,
                        text,
                        probe_height,
                        container_width,
                        paragraph_rtl
                    );
                    available = scripz__flow_segments_width(&segments);

                    line_start = pos;
                    segment_width =
                        line_over =
                        line_under = 0.0f;
                    tail_width =
                        tail_over =
                        tail_under = 0.0f;
                    last_break = (scripz_size)-1;
                }
                else if (
                    segment_width + byte_cluster_advance > available &&
                    last_break != (scripz_size)-1 &&
                    pos > line_start
                )
                {
                    // no room for the byte cluster, and there is a soft break available

                    const float over = SCRIPZ_MAX(snap_over, paragraph->strut_over);
                    const float under = SCRIPZ_MAX(snap_under, paragraph->strut_under);
                    SCRIPZ_TRY(scripz__flow_push(
                        &writer,
                        &segments,
                        &band,
                        paragraph_id,
                        levels,
                        breaks,
                        indices,
                        line_start,
                        last_break,
                        paragraph->base_level,
                        snap_width,
                        over,
                        under
                    ));
                    paragraph_pushed_line = scripz_true;

                    // only go to the next band if
                    // there are no more segments available in this band
                    if (segments.index + 1 < segments.len)
                    {
                        segments.index++;
                    }
                    else
                    {
                        scripz__flow_band_close(&band, text);
                        scripz__flow_band_open(
                            &flow,
                            &segments,
                            &band,
                            text,
                            probe_height,
                            container_width,
                            paragraph_rtl
                        );
                    }
                    available = scripz__flow_segments_width(&segments);

                    line_start = last_break;
                    segment_width = tail_width;
                    line_over = tail_over;
                    line_under = tail_under;
                    last_break = (scripz_size)-1;
                }

                if (soft && pos > line_start)
                {
                    // update the available break position in this band

                    snap_width = segment_width;
                    snap_over = line_over;
                    snap_under = line_under;
                    last_break = pos;
                    tail_width =
                        tail_over =
                        tail_under = 0.0f;
                }

                segment_width += byte_cluster_advance;
                line_over = SCRIPZ_MAX(line_over, run->over);
                line_under = SCRIPZ_MAX(line_under, run->under);
                tail_width += byte_cluster_advance;
                tail_over = SCRIPZ_MAX(tail_over, run->over);
                tail_under = SCRIPZ_MAX(tail_under, run->under);

                for (scripz_size k = byte_cluster_start; k < i; k++)
                {
                    const scripz_glyph * const glyph = rtl ? (glyphs + glyphs_len - k - 1) : glyphs + k;
                    indices[pos++] = (scripz_u32)((mems_ptr)glyph - (mems_ptr)text->buffer);
                }
            }
        }

        if (pos > line_start)
        {
            // no hard break, flush remaining content

            const float over = SCRIPZ_MAX(line_over, paragraph->strut_over);
            const float under = SCRIPZ_MAX(line_under, paragraph->strut_under);
            SCRIPZ_TRY(scripz__flow_push(
                &writer,
                &segments,
                &band,
                paragraph_id,
                levels,
                breaks,
                indices,
                line_start,
                pos,
                paragraph->base_level,
                segment_width,
                over,
                under
            ));
            paragraph_pushed_line = scripz_true;
        }

        if (!paragraph_pushed_line)
        {
            // flush a line for empty paragraphs ('\n' only paragraphs)

            SCRIPZ_TRY(scripz__flow_push(
                &writer,
                &segments,
                &band,
                paragraph_id,
                levels,
                breaks,
                indices,
                line_start,
                pos,
                paragraph->base_level,
                0.0f,
                paragraph->strut_over,
                paragraph->strut_under
            ));
            paragraph_pushed_line = scripz_true;
        }

        scripz__flow_band_close(&band, text);
    }

    text->height = band.y;

    // fit width to max_line_width if we are flowing in unbounded width
    // otherwise set to the specified fow width
    text->width = width <= 0.0f ? writer.max_line_width : width;

    if (writer.last_error != scripz_ok) SCRIPZ_SET_ERROR(text, writer.last_error);
    if (scripz__text_writer_end_flow(&writer) != scripz_ok) SCRIPZ_SET_ERROR(text, scripz_error);

    return scripz_ok;
}

// a flow that fails (out of room part way, its error returned from deep
// in it) leaves its text in error and without lines: none half written,
// none of an earlier flow's left pointing into what it overwrote
SCRIPZ_EXPORT scripz_result scripz_text_flow2(
    scripz_text * text,
    float width,
    const scripz_flow_options * options
)
{
    SCRIPZ_GUARD(text);
    const scripz_result result = scripz__text_flow(text, width, options);
    if (result != scripz_ok)
    {
        text->lines_len = 0;
        text->segments_len = 0;
        text->last_error = result;
    }
    return result;
}

SCRIPZ_EXPORT scripz_result scripz_text_measure(
    const scripz_text * const text,
    float * const width,
    float * const height
)
{
    SCRIPZ_GUARD(text);

    float max_width = 0.0f;

    scripz__iter iter;
    scripz__iter_init(&iter, text);

    float line_width = 0.0f;
    const scripz_segment * segment;
    while (scripz__iter_next_segment(&iter, &segment))
    {
        if (segment->flags & scripz_segment_flag_line)
        {
            max_width = SCRIPZ_MAX(max_width, line_width);
            line_width = 0.0f;
        }

        line_width +=  segment->width - segment->trailing;
    }
    max_width = SCRIPZ_MAX(max_width, line_width);

    *width = max_width;
    *height = text->height;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_size scripz_text_get_paragraphs_len(const scripz_text * const text)
{
    return text->last_error == scripz_ok ? text->paragraphs_len : 0;
}

SCRIPZ_EXPORT const scripz_paragraph * scripz_text_get_paragraph(
    const scripz_text * const text,
    const scripz_size index
)
{
    if (text->last_error != scripz_ok) return SCRIPZ_NULL;
    const scripz_u32 offset = ((scripz_u32 *)((scripz_u8 *)text->buffer + text->paragraph_indices_offset))[index];
    return (const scripz_paragraph *)((scripz_u8 *)text->buffer + offset);
}

SCRIPZ_EXPORT const scripz_run * scripz_text_get_run(const scripz_text * const text, const scripz_size index)
{
    if (text->last_error != scripz_ok) return SCRIPZ_NULL;
    const scripz_u32 offset = ((scripz_u32 *)((scripz_u8 *)text->buffer + text->run_indices_offset))[index];
    return (const scripz_run *)((scripz_u8 *)text->buffer + offset);
}

SCRIPZ_EXPORT const scripz_segment * scripz_text_get_line(
    const scripz_text * text,
    scripz_size index
)
{
    if (text->last_error != scripz_ok) return SCRIPZ_NULL;
    const scripz_u32 * const line_indices = (const scripz_u32 *)((mems_ptr)text->buffer + text->line_indices_offset);
    return (const scripz_segment *)(
        (scripz_u8 *)text->buffer +
        line_indices[index]
    );
}

SCRIPZ_EXPORT const scripz_segment * scripz_text_get_segment(
    const scripz_text * const text,
    const scripz_size index
)
{
    if (text->last_error != scripz_ok) return SCRIPZ_NULL;
    return (const scripz_segment *)(
        (scripz_u8 *)text->buffer +
        text->segments_offset +
        (sizeof(scripz_segment) * index));
}

static const scripz_glyph * scripz__text_get_visual_glyph(const scripz_text * const text, const scripz_size index)
{
    return ((const scripz_glyph *)((scripz_u8 *)text->buffer + text->visual_glyph_indices_offset)) + index;
}

SCRIPZ_EXPORT scripz_size scripz_paragraph_get_utf8_len(const scripz_paragraph * const paragraph)
{
    return paragraph->utf8_len;
}

SCRIPZ_EXPORT scripz_size scripz_paragraph_get_codepoints_len(const scripz_paragraph * const paragraph)
{
    return paragraph->codepoints_len;
}

SCRIPZ_EXPORT const scripz_u8 * scripz_paragraph_get_utf8(const scripz_paragraph * const paragraph)
{
    if (paragraph->utf8_len > 0)
    {
        return (const scripz_u8 *)(paragraph + 1);
    }

    return SCRIPZ_NULL;
}

SCRIPZ_EXPORT const scripz_i32 * scripz_paragraph_get_codepoints(const scripz_paragraph * const paragraph)
{
    if (paragraph->codepoints_len > 0)
    {
        return (scripz_i32 *)((mems_ptr)(paragraph + 1) + paragraph->codepoints_index);
    }

    return SCRIPZ_NULL;
}

SCRIPZ_EXPORT const scripz_u32 * scripz_paragraph_get_indices(const scripz_paragraph * const paragraph)
{
    if (paragraph->codepoints_len > 0)
    {
        return (scripz_u32 *)((mems_ptr)(paragraph + 1) + paragraph->indices_index);
    }

    return SCRIPZ_NULL;
}

SCRIPZ_EXPORT const scripz_u8 * scripz_paragraph_get_levels(const scripz_paragraph * const paragraph)
{
    if (paragraph->codepoints_len > 0)
    {
        return (scripz_u8 *)((mems_ptr)(paragraph + 1) + paragraph->levels_index);
    }

    return SCRIPZ_NULL;
}

SCRIPZ_EXPORT const scripz_break_flag * scripz_paragraph_get_breaks(const scripz_paragraph * const paragraph)
{
    if (paragraph->codepoints_len > 0)
    {
        return (scripz_break_flag *)((mems_ptr)(paragraph + 1) + paragraph->breaks_index);
    }

    return SCRIPZ_NULL;
}

SCRIPZ_EXPORT scripz_result scripz_display_iter_init(
    scripz_display_iter ** const iter,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    *required_size = sizeof(scripz_display_iter);

    if (buffer_len < *required_size) return scripz_alloc;

    *iter = (scripz_display_iter *)buffer;

    return scripz_ok;
}

SCRIPZ_EXPORT scripz_result scripz_display_iter_init_alloc(
    scripz_display_iter ** const iter,
    const mems_allocator * const allocator
)
{
    scripz_size required_size;

    SCRIPZ_ENSURE(scripz_display_iter_init(
        SCRIPZ_NULL,
        0,
        SCRIPZ_NULL,
        &required_size
    ) == scripz_alloc);

    void * const buffer = mems_allocator_alloc(allocator, MEMS_ALIGN_DEFAULT, required_size);
    if (buffer == SCRIPZ_NULL) return scripz_alloc;

    SCRIPZ_ENSURE(scripz_display_iter_init(
        iter,
        required_size,
        buffer,
        &required_size
    ) == scripz_ok);

    return scripz_ok;
}

SCRIPZ_EXPORT void scripz_display_iter_deinit_alloc(
    scripz_display_iter * const iter,
    const mems_allocator * allocator
)
{
    mems_allocator_free(allocator, iter);
}

SCRIPZ_EXPORT scripz_result scripz_display_iter_begin(
    scripz_display_iter * const iter,
    const scripz_text * const text,
    const scripz_align align
)
{
    *iter = (scripz_display_iter){
        .align = align,
    };
    scripz__iter_init(&iter->iter, text);

    // (a text in error, as one whose flow ran out of room, has nothing to
    // display: its lines may be counted but not written)
    if (text->last_error != scripz_ok)
    {
        iter->state = scripz__display_iter_state_done;
        return text->last_error;
    }

    return scripz_ok;
}

static float scripz__halign_x(
    const scripz_align align,
    const scripz_segment * const segment,
    const float box_left,
    const float box_width
)
{
    float f, leading, trailing;
    switch (align)
    {
        case scripz_align_left:
        {
            f = 0.0f;
            leading = segment->leading;
            trailing = segment->trailing;
        } break;
        case scripz_align_center:
        {
            f = 0.5f;
            leading = segment->leading;
            trailing = segment->trailing;
        } break;
        case scripz_align_right:
        {
            f = 1.0f;
            leading = segment->leading;
            trailing = segment->trailing;
        } break;
        case scripz_align_margin_left:
        {
            f = 0.0f;
            leading = segment->leading - segment->leading_margin;
            trailing = segment->trailing - segment->trailing_margin;
        } break;
        case scripz_align_margin_right:
        {
            f = 1.0f;
            leading = segment->leading - segment->leading_margin;
            trailing = segment->trailing - segment->trailing_margin;
        } break;
        case scripz_align_start:
        {
            f = 0.0f;
            leading = 0.0f;
            trailing = 0.0f;
        } break;
        default: SCRIPZ_ABORT();
    }

    const float ref_width = segment->width - leading - trailing;
    return box_left - leading + f * (box_width - ref_width);
}

SCRIPZ_EXPORT scripz_bool scripz_display_iter_next(
    scripz_display_iter * const iter,
    scripz_display * const display
)
{
    while (iter->state != scripz__display_iter_state_done)
    {
        if (iter->state == scripz__display_iter_state_init)
        {
            iter->state = scripz__display_iter_state_line;
        }

        if (iter->state == scripz__display_iter_state_line)
        {
            const scripz_segment * segment;
            if (!scripz__iter_next_segment(&iter->iter, &segment))
            {
                iter->state = scripz__display_iter_state_done;
                break;
            }

            const scripz_u32 start_glyph = iter->iter.segment_start_glyph;

            iter->glyphs_index = 0;
            iter->glyphs_len = segment->end_glyph - start_glyph;
            iter->glyph_indices = (scripz_u32 *)(
                (mems_ptr)iter->iter.text->buffer + iter->iter.text->visual_glyph_indices_offset
            ) + start_glyph;
            iter->glyph = SCRIPZ_NULL;
            iter->stage_glyph = SCRIPZ_NULL;

            const float available = SCRIPZ_MIN(
                segment->x1,
                iter->iter.text->width
            ) - segment->x0;

            iter->pen_y = segment->y;
            iter->pen_x = scripz__halign_x(
                iter->align,
                segment,
                segment->x0,
                available
            );
            // (on a pixel grid: from a whole pixel, half a one rounded down)
            if (segment->flags & scripz_segment_flag_pixel_grid) iter->pen_x = scripz__floor(iter->pen_x + 1e-3f);

            iter->segment = segment;
            iter->state = scripz__display_iter_state_segment;

            if (segment->flags & scripz_segment_flag_line)
            {
                *display = (scripz_display){
                    .kind = scripz_display_kind_line,
                    .data.line = (scripz_display_line){
                        .id = iter->line_index++,
                        .paragraph_id = segment->paragraph_id,
                        .y = segment->y,
                        .leading = segment->leading,
                        .trailing = segment->trailing,
                    },
                };

                return scripz_true;
            }
        }

        if (iter->state == scripz__display_iter_state_segment)
        {
            if (iter->glyphs_index >= iter->glyphs_len)
            {
                iter->glyphs_index = 0;
                iter->glyphs_len = 0;
                iter->glyph_indices = SCRIPZ_NULL;
                iter->glyph = SCRIPZ_NULL;
                iter->state = scripz__display_iter_state_line;
                continue;
            }

            const scripz_glyph * const glyph = (const scripz_glyph *)((scripz_u8 *)iter->iter.text->buffer + iter->glyph_indices[iter->glyphs_index++]);

            if (
                iter->glyph == SCRIPZ_NULL ||
                iter->glyph->run_id != glyph->run_id
            )
            {
                const scripz_run * const run = scripz_text_get_run(iter->iter.text, glyph->run_id);
                const float em = run->ascent + run->descent;
                float underline_y = run->descent * 0.5f, strike_y = -run->ascent * 0.28f, line_size = em * 0.06f;
                if (run->flags & scripz_run_flag_pixel_grid)
                {
                    // (a font pixel thick, on its rows: the first below the baseline, and
                    // one about the middle of its lowercase)
                    const float k = run->pixel_scale > 0u ? (float)run->pixel_scale : 1.0f;
                    underline_y = scripz__floor(run->descent * 0.5f / k) * k;
                    strike_y = -(scripz__round(run->ascent * 0.28f / k) + 1.0f) * k;
                    line_size = k;
                }

                float segment_x = iter->pen_x;
                *display = (scripz_display){
                    .kind = scripz_display_kind_segment,
                    .data.segment = (scripz_display_segment){
                        .id = iter->segment_index++,
                        .font_id = run->font_id,
                        .coords = run->axis_count > 0u ? run->coords : SCRIPZ_NULL,
                        .axis_count = run->axis_count,
                        .instance_id = (scripz_u64)run->instance_id[0] | (scripz_u64)run->instance_id[1] << 32,
                        .tag = run->tag,
                        .flags = run->flags,
                        .scale = run->scale,
                        .pixel_scale = run->pixel_scale,
                        .x = segment_x,
                        .underline_y = underline_y,
                        .underline_size = line_size,
                        .strike_y = strike_y,
                        .strike_size = line_size,
                    },
                };
                iter->stage_glyph = glyph;
                iter->state = scripz__display_iter_state_glyph;

                return scripz_true;
            }
            else
            {
                iter->stage_glyph = glyph;
                iter->state = scripz__display_iter_state_glyph;
            }
        }

        if (iter->state == scripz__display_iter_state_glyph)
        {
            iter->glyph = iter->stage_glyph;
            iter->stage_glyph = SCRIPZ_NULL;

            *display = (scripz_display){
                .kind = scripz_display_kind_glyph,
                .data.glyph = {
                    .x = iter->pen_x,
                    .y = iter->pen_y,
                    .id = iter->glyph->id,
                    .cluster = iter->glyph->cluster,
                    .advance_x = iter->glyph->advance_x,
                    .advance_y = iter->glyph->advance_y,
                    .offset_x = iter->glyph->offset_x,
                    .offset_y = iter->glyph->offset_y,
                }
            };
            iter->pen_x += iter->glyph->advance_x;
            iter->pen_y += iter->glyph->advance_y;

            iter->state = scripz__display_iter_state_segment;
            return scripz_true;
        }

        SCRIPZ_PANIC("invalid display iteration");
    }

    return scripz_false;
}

static void scripz__text_writer_init(
    scripz__text_writer * const writer,
    scripz_text * const text
)
{
    SCRIPZ_ASSERT(
        MEMS_ALIGNOF(scripz_u32) == MEMS_ALIGNOF(scripz_paragraph) &&
        MEMS_ALIGNOF(scripz_u32) == MEMS_ALIGNOF(scripz_run) &&
        MEMS_ALIGNOF(scripz_u32) == MEMS_ALIGNOF(scripz_glyph) &&
        MEMS_ALIGNOF(scripz_u32) == MEMS_ALIGNOF(scripz_segment)
    );
    SCRIPZ_ASSERT(MEMS_IS_ALIGNED((mems_ptr)text->buffer, MEMS_ALIGNOF(scripz_u32)));

    *writer = (scripz__text_writer){
        .text = text,
        .last_error = scripz_ok,
        .run_id = (scripz_u32)-1,
    };

    mems_bump_init(&writer->bump, text->buffer_len, text->buffer);
    writer->bump.len = text->len;
    writer->required_size = text->len;
}

static scripz_result scripz__text_writer_finish(scripz__text_writer * const writer)
{
    if (writer->paragraph_glyphs_len > writer->text->paragraph_max_glyphs) writer->text->paragraph_max_glyphs = writer->paragraph_glyphs_len;
    writer->paragraph_glyphs_len = 0;

    const scripz_size paragraphs_len = writer->text->paragraphs_len;
    const scripz_size glyphs_len = writer->text->glyphs_len;
    const scripz_size runs_len = writer->text->runs_len;

    writer->required_size += sizeof(scripz_u32) * paragraphs_len;
    writer->required_size += sizeof(scripz_u32) * runs_len;
    writer->required_size += sizeof(scripz_u32) * glyphs_len * 2;
    writer->required_size += sizeof(scripz_u8) * writer->text->paragraph_max_glyphs;
    SCRIPZ_GUARD(writer);

    writer->text->paragraph_indices_offset = writer->bump.len;
    scripz_u32 * const paragraph_indices = mems_bump_alloc(&writer->bump, 1, sizeof(scripz_u32) * paragraphs_len);
    if (paragraph_indices == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    writer->text->run_indices_offset = writer->bump.len;
    scripz_u32 * const run_indices = mems_bump_alloc(&writer->bump, 1, sizeof(scripz_u32) * runs_len);
    if (run_indices == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    writer->text->glyph_indices_offset = writer->bump.len;
    scripz_u32 * const glyph_indices = mems_bump_alloc(&writer->bump, 1, sizeof(scripz_u32) * glyphs_len);
    if (glyph_indices == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    writer->text->visual_glyph_indices_offset = writer->bump.len;
    void * const visual_glyph_indices = mems_bump_alloc(&writer->bump, 1, sizeof(scripz_u32) * glyphs_len);
    if (visual_glyph_indices == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    writer->text->scratch_levels_offset = writer->bump.len;
    void * const levels_scratch = mems_bump_alloc(&writer->bump, 1, sizeof(scripz_u8) * writer->text->paragraph_max_glyphs);
    if (levels_scratch == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    scripz__iter iter;
    scripz__iter_init(&iter, writer->text);

    const scripz_paragraph * paragraph;
    const scripz_run * run;
    const scripz_glyph * glyph;

    scripz_size pi = 0;
    scripz_size ri = 0;
    scripz_size gi = 0;
    while (scripz__iter_next_paragraph(&iter, &paragraph))
    {
        paragraph_indices[pi++] = (scripz_u32)((mems_ptr)paragraph - (mems_ptr)writer->text->buffer);
        while (scripz__iter_next_run(&iter, &run))
        {
            run_indices[ri++] = (scripz_u32)((mems_ptr)run - (mems_ptr)writer->text->buffer);
            while (scripz__iter_next_glyph(&iter, &glyph))
            {
                glyph_indices[gi++] = (scripz_u32)((mems_ptr)glyph - (mems_ptr)writer->text->buffer);
            }
        }
    }

    writer->text->len = writer->bump.len;
    writer->text->lines_len = 0;
    writer->text->segments_len = 0;

    return scripz_ok;
}

static scripz_result scripz__text_writer_begin_paragraph(
    scripz__text_writer * const writer,
    const scripz_paragraph * const paragraph,
    const scripz_size utf8_len,
    const scripz_u8 * const utf8,
    const scripz_size codepoints_len,
    const scripz_i32 * const codepoints,
    const scripz_u32 * const indices,
    const scripz_u8 * const levels,
    const kbts_break_flags * const kbreaks
)
{
    writer->required_size += sizeof(scripz_paragraph);
    writer->required_size += utf8_len;
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_i32));
    writer->required_size += codepoints_len * sizeof(scripz_i32); // codepoints
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_u32));
    writer->required_size += codepoints_len * sizeof(scripz_u32); // indices
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_u8));
    writer->required_size += codepoints_len * sizeof(scripz_u8); // levels
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_u8));
    writer->required_size += codepoints_len * sizeof(scripz_u8); // breaks
    if (writer->paragraph_glyphs_len > writer->text->paragraph_max_glyphs) writer->text->paragraph_max_glyphs = writer->paragraph_glyphs_len;
    writer->paragraph_glyphs_len = 0;

    SCRIPZ_GUARD(writer);
    writer->paragraph = (scripz_paragraph *)mems_bump_alloc(&writer->bump, 1, sizeof(scripz_paragraph));
    if (writer->paragraph == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    const scripz_size start = writer->bump.len;
    scripz_u8 * const utf8_copy = (scripz_u8 *)mems_bump_alloc(&writer->bump, MEMS_ALIGNOF(scripz_u8), utf8_len);
    if (utf8_copy == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    scripz_i32 * const codepoints_copy = (scripz_i32 *)mems_bump_alloc(&writer->bump, MEMS_ALIGNOF(scripz_i32), codepoints_len * sizeof(scripz_i32));
    if (codepoints_copy == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);
    const scripz_size codepoints_index = (writer->bump.len - start) - codepoints_len * sizeof(scripz_i32);
    SCRIPZ_ASSERT((mems_ptr)codepoints_copy == (mems_ptr)(writer->paragraph + 1) + codepoints_index);

    scripz_u32 * const indices_copy = (scripz_u32 *)mems_bump_alloc(&writer->bump, MEMS_ALIGNOF(scripz_u32), codepoints_len * sizeof(scripz_u32));
    if (indices_copy == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);
    const scripz_size indices_index = (writer->bump.len - start) - codepoints_len * sizeof(scripz_u32);
    SCRIPZ_ASSERT((mems_ptr)indices_copy == (mems_ptr)(writer->paragraph + 1) + indices_index);

    scripz_u8 * const levels_copy = (scripz_u8 *)mems_bump_alloc(&writer->bump, MEMS_ALIGNOF(scripz_u8), codepoints_len * sizeof(scripz_u8));
    if (levels_copy == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);
    const scripz_size levels_index = (writer->bump.len - start) - codepoints_len * sizeof(scripz_u8);
    SCRIPZ_ASSERT((mems_ptr)levels_copy == (mems_ptr)(writer->paragraph + 1) + levels_index);

    scripz_break_flag * const breaks_copy = (scripz_break_flag *)mems_bump_alloc(&writer->bump, MEMS_ALIGNOF(scripz_break_flag), codepoints_len * sizeof(scripz_break_flag));
    if (breaks_copy == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);
    const scripz_size breaks_index = (writer->bump.len - start) - codepoints_len * sizeof(scripz_break_flag);
    SCRIPZ_ASSERT((mems_ptr)breaks_copy == (mems_ptr)(writer->paragraph + 1) + breaks_index);

    *(writer->paragraph) = *paragraph;
    writer->text->paragraphs_len++;
    *(writer->paragraph) = (scripz_paragraph){
        .base_level = paragraph->base_level,
        .cluster = paragraph->cluster,
        .utf8_len = utf8_len,
        .codepoints_len = codepoints_len,
        .len = writer->bump.len - start,
        .codepoints_index = codepoints_index,
        .indices_index = indices_index,
        .levels_index = levels_index,
        .breaks_index = breaks_index,
    };
    writer->glyph = SCRIPZ_NULL;

    SCRIPZ_MEMCPY(utf8_copy, utf8, utf8_len);
    SCRIPZ_MEMCPY(codepoints_copy, codepoints, codepoints_len * sizeof(scripz_i32));
    SCRIPZ_MEMCPY(indices_copy, indices, codepoints_len * sizeof(scripz_u32));
    SCRIPZ_MEMCPY(levels_copy, levels, codepoints_len * sizeof(scripz_u8));

    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        const scripz__bidi_class c = scripz__bidi_uba_class(codepoints[i]);
        scripz_break_flag flags = 0;
        const scripz_bool is_whitespace = c == scripz__bidi_class_ws || c == scripz__bidi_class_s;
        const kbts_break_flags break_flags = kbreaks[i];
        flags |= (scripz_break_flag)((break_flags & KBTS_BREAK_FLAG_LINE_SOFT) != 0) * scripz_break_flag_soft_break;
        flags |= (scripz_break_flag)((break_flags & KBTS_BREAK_FLAG_LINE_HARD) != 0) * scripz_break_flag_hard_break;
        flags |= (scripz_break_flag)((break_flags & KBTS_BREAK_FLAG_WORD) != 0) * scripz_break_flag_word_break;
        flags |= (scripz_break_flag)((break_flags & KBTS_BREAK_FLAG_GRAPHEME) != 0) * scripz_break_flag_grapheme_break;
        flags |= (scripz_break_flag)((break_flags & KBTS_BREAK_FLAG_DIRECTION) != 0) * scripz_break_flag_direction_break;
        flags |= (scripz_break_flag)((break_flags & KBTS_BREAK_FLAG_SCRIPT) != 0) * scripz_break_flag_script_break;
        flags |= (scripz_break_flag)is_whitespace * scripz_break_flag_is_whitespace;

        breaks_copy[i] = flags;
    }

    return scripz_ok;
}

static scripz_result scripz__text_writer_begin_run(
    scripz__text_writer * const writer,
    const scripz_run * const run
)
{
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_run));
    writer->required_size += sizeof(scripz_run);
    writer->text->runs_len++;
    SCRIPZ_GUARD(writer);

    writer->run = (scripz_run *)mems_bump_alloc(&writer->bump, MEMS_ALIGNOF(scripz_run), sizeof(scripz_run));
    if (writer->run == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    *(writer->run) = *run;
    writer->paragraph->runs_len++;
    writer->run->glyphs_len = 0;
    writer->run_id++;
    writer->glyph = SCRIPZ_NULL;

    return scripz_ok;
}

static scripz_result scripz__text_writer_push_glyph(
    scripz__text_writer * const writer,
    const scripz_glyph * const glyph
)
{
    writer->required_size += sizeof(scripz_glyph);
    writer->text->glyphs_len++;
    writer->paragraph_glyphs_len++;
    SCRIPZ_GUARD(writer);

    scripz_glyph * const add_glyph = (scripz_glyph *)mems_bump_alloc(&writer->bump, 1, sizeof(scripz_glyph));
    if (add_glyph == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    writer->run->glyphs_len++;
    *add_glyph = *glyph;
    writer->glyph = add_glyph;

    return scripz_ok;
}

static int scripz__rect_compare(const void * const a, const void * const b)
{
    const scripz_rect * const a_rect = (const scripz_rect *)a;
    const scripz_rect * const b_rect = (const scripz_rect *)b;

    if (a_rect->y0 < b_rect->y0) return -1;
    if (a_rect->y0 > b_rect->y0) return 1;
    if (a_rect->x0 < b_rect->x0) return -1;
    if (a_rect->x0 > b_rect->x0) return 1;
    return 0;
}

static void scripz__rect_sort(
    const scripz_size len,
    scripz_rect * const rects
)
{
    SCRIPZ_QSORT(rects, len, sizeof(scripz_rect), scripz__rect_compare);
}

static scripz_result scripz__text_writer_begin_flow(
    scripz__text_writer * const writer,
    const scripz_flow_options * const options,
    scripz_u32 ** visual_indices
)
{
    writer->required_size = writer->text->len;
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_u32));
    writer->required_size += options->rects_len * sizeof(scripz_u32); // active rectangle indices
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(float));
    writer->required_size += (options->rects_len + 1) * sizeof(float); // x0 segments per line
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(float));
    writer->required_size += (options->rects_len + 1) * sizeof(float); // x1 segments per line
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_rect));
    writer->required_size += options->rects_len * sizeof(scripz_rect);
    writer->required_size = MEMS_ALIGN_FORWARD(writer->required_size, MEMS_ALIGNOF(scripz_segment));
    writer->bump.len = writer->text->len;

    const scripz_u32 * const glyph_indices = (scripz_u32 *)((scripz_u8 *)writer->text->buffer + writer->text->glyph_indices_offset);
    *visual_indices = (scripz_u32 *)((scripz_u8 *)writer->text->buffer + writer->text->visual_glyph_indices_offset);
    SCRIPZ_MEMCPY(*visual_indices, glyph_indices, sizeof(scripz_u32) * writer->text->glyphs_len);

    writer->text->rects_len = options->rects_len;

    scripz_u32 * const active_rects = (scripz_u32 *)mems_bump_alloc(
        &writer->bump,
        MEMS_ALIGNOF(scripz_u32),
        options->rects_len * sizeof(scripz_u32)
    );
    if (active_rects == SCRIPZ_NULL) return scripz_alloc;

    float * const segment_x0 = (float *)mems_bump_alloc(
        &writer->bump,
        MEMS_ALIGNOF(float),
        (options->rects_len + 1) * sizeof(float)
    );
    if (segment_x0 == SCRIPZ_NULL) return scripz_alloc;

    float * const segment_x1 = (float *)mems_bump_alloc(
        &writer->bump,
        MEMS_ALIGNOF(float),
        (options->rects_len + 1) * sizeof(float)
    );
    if (segment_x1 == SCRIPZ_NULL) return scripz_alloc;

    scripz_rect * const rects = (scripz_rect *)mems_bump_alloc(
        &writer->bump,
        MEMS_ALIGNOF(scripz_rect),
        options->rects_len * sizeof(scripz_rect)
    );
    if (rects == SCRIPZ_NULL) return scripz_alloc;

    writer->text->segment_x0_offset = (scripz_size)((mems_ptr)segment_x0 - (mems_ptr)writer->text->buffer);
    writer->text->segment_x1_offset = (scripz_size)((mems_ptr)segment_x1 - (mems_ptr)writer->text->buffer);
    writer->text->active_rects_offset = (scripz_size)((mems_ptr)active_rects - (mems_ptr)writer->text->buffer);
    writer->text->rects_offset = (scripz_size)((mems_ptr)rects - (mems_ptr)writer->text->buffer);

    SCRIPZ_MEMCPY(rects, options->rects, options->rects_len * sizeof(scripz_rect));
    scripz__rect_sort(options->rects_len, rects);
    if (!mems_bump_align(&writer->bump, MEMS_ALIGNOF(scripz_segment))) return scripz_alloc;

    writer->text->segments_offset = writer->bump.len;
    writer->text->lines_len = 0;
    writer->text->segments_len = 0;
    writer->max_line_width = 0.0f;

    return scripz_ok;
}

static scripz_result scripz__text_writer_end_flow(scripz__text_writer * const writer)
{
    scripz_u32 * const line_indices = (scripz_u32 *)mems_bump_alloc(
        &writer->bump,
        MEMS_ALIGNOF(scripz_u32),
        writer->text->lines_len * sizeof(scripz_u32)
    );
    if (line_indices == SCRIPZ_NULL) return scripz_alloc;

    writer->text->line_indices_offset = (scripz_size)((mems_ptr)line_indices - (mems_ptr)writer->text->buffer);

    const scripz_segment * const segments = (const scripz_segment *)((mems_ptr)writer->text->buffer + writer->text->segments_offset);

    scripz_size j = 0;
    for (scripz_size i = 0; i < writer->text->segments_len; i++)
    {
        const scripz_segment * const segment = segments + i;

        if (segment->flags & scripz_segment_flag_line)
        {
            line_indices[j++] = (scripz_u32)((mems_ptr)segment - (mems_ptr)writer->text->buffer);
        }
    }

    return scripz_ok;
}

static scripz_result scripz__text_writer_push_segment(
    scripz__text_writer * const writer,
    scripz_segment * const segment
)
{
    writer->required_size += sizeof(scripz_segment);
    SCRIPZ_GUARD(writer);

    // already aligned from init
    scripz_segment * const add_segment = (scripz_segment *)mems_bump_alloc(&writer->bump, 1, sizeof(scripz_segment));
    if (add_segment == SCRIPZ_NULL) SCRIPZ_SET_ERROR(writer, scripz_alloc);

    *add_segment = *segment;
    writer->text->segments_len++;
    writer->text->lines_len += ((segment->flags & scripz_segment_flag_line) != 0);
    writer->max_line_width = SCRIPZ_MAX(writer->max_line_width, segment->x1);

    return scripz_ok;
}

static void scripz__iter_init(scripz__iter * const iter, const scripz_text * const text)
{
    *iter = (scripz__iter){
        .text = text,
        .paragraphs_len = text->paragraphs_len,
        .segments_len = text->segments_len,
    };
}

static scripz_bool scripz__iter_next_paragraph(
    scripz__iter * const iter,
    const scripz_paragraph ** const paragraph
)
{
    if (iter->paragraph_index >= iter->paragraphs_len) return scripz_false;
    *paragraph = (scripz_paragraph *)((scripz_u8 *)iter->text->buffer + iter->index);
    iter->index += sizeof(scripz_paragraph) + (*paragraph)->len;
    iter->paragraph_index++;
    iter->run_index = 0;
    iter->runs_len = (*paragraph)->runs_len;

    return scripz_true;
}

static scripz_bool scripz__iter_next_run(
    scripz__iter * const iter,
    const scripz_run ** const run
)
{
    if (iter->run_index >= iter->runs_len) return scripz_false;
    iter->index = MEMS_ALIGN_FORWARD(iter->index, MEMS_ALIGNOF(scripz_run));
    *run = (scripz_run *)((scripz_u8 *)iter->text->buffer + iter->index);
    iter->index += sizeof(scripz_run);
    iter->run_index++;
    iter->glyph_index = 0;
    iter->glyphs_len = (*run)->glyphs_len;

    return scripz_true;
}

static scripz_bool scripz__iter_next_glyph(
    scripz__iter * const iter,
    const scripz_glyph ** const glyph
)
{
    if (iter->glyph_index >= iter->glyphs_len) return scripz_false;
    *glyph = (scripz_glyph *)((scripz_u8 *)iter->text->buffer + iter->index);
    iter->index += sizeof(scripz_glyph);
    iter->glyph_index++;

    return scripz_true;
}

static scripz_bool scripz__iter_next_all_glyphs(
    scripz__iter * const iter,
    scripz_size * const glyphs_len,
    const scripz_glyph ** const glyphs
)
{
    if (iter->glyph_index >= iter->glyphs_len) return scripz_false;
    *glyphs_len = iter->glyphs_len - iter->glyph_index;
    *glyphs = (scripz_glyph *)((scripz_u8 *)iter->text->buffer + iter->index);
    iter->index += sizeof(scripz_glyph) * (*glyphs_len);
    iter->glyph_index = iter->glyphs_len;

    return scripz_true;
}

static scripz_bool scripz__iter_next_segment(
    scripz__iter * const iter,
    const scripz_segment ** segment
)
{
    if (iter->segment_index >= iter->segments_len) return scripz_false;
    *segment = ((scripz_segment *)(
        (scripz_u8 *)iter->text->buffer + iter->text->segments_offset)
    ) + (iter->segment_index++);

    iter->segment_start_glyph = iter->segment_end_glyph;
    iter->segment_end_glyph = (*segment)->end_glyph;

    return scripz_true;
}

static scripz_result scripz__iter_get_segment_glyphs(
    scripz__iter * const iter,
    scripz_size * const glyphs_len,
    const scripz_glyph *** const glyphs,
    const scripz_size buffer_len,
    void * const buffer,
    scripz_size * const required_size
)
{
    *glyphs_len = iter->segment_end_glyph - iter->segment_start_glyph;

    *required_size = (*glyphs_len) * sizeof(scripz_glyph *);

    if (buffer_len < *required_size) return scripz_alloc;

    const scripz_u32 * const indices = (
        (const scripz_u32 *)(
            (scripz_u8 *)iter->text->buffer +
            iter->text->visual_glyph_indices_offset
        ) + iter->segment_start_glyph
    );

    const scripz_glyph ** glyph_ptrs = (const scripz_glyph **)buffer;
    const scripz_size len = *glyphs_len;
    for (scripz_size i = 0; i < len; i++)
    {
        glyph_ptrs[i] = (const scripz_glyph *)((scripz_u8 *)iter->text->buffer + indices[i]);
    }
    *glyphs = glyph_ptrs;

    return scripz_ok;
}

/*  ===================================================
    BIDI TEXT RESOLUTION
    =================================================== */

/* Full BiDi documenation: https://unicode.org/reports/tr9/ */

static const scripz__bidi_bracket_entry scripz__bidi_brackets[];
static const scripz_size scripz__bidi_brackets_len;

static scripz_bool scripz__bidi_is_isolate_init(const scripz__bidi_class cls)
{
    return cls == scripz__bidi_class_lri ||
        cls == scripz__bidi_class_rli ||
        cls == scripz__bidi_class_fsi;
}

static scripz__bidi_bracket_kind scripz__bidi_get_bracket(
    const scripz_u32 cp,
    scripz_u32 * const pair
)
{
    for (size_t i = 0; i < scripz__bidi_brackets_len; i++)
    {
        if (scripz__bidi_brackets[i].cp == cp)
        {
            if (pair)
            {
                *pair = scripz__bidi_brackets[i].pair;
            }
            return scripz__bidi_brackets[i].kind;
        }
    }

    return 0;
}

static scripz_u32 scripz__bidi_bracket_canon(const scripz_u32 cp)
{
    if (cp == 0x2329) return 0x3008;
    if (cp == 0x232A) return 0x3009;
    return cp;
}

static void scripz__bidi_bd9_match(
    const scripz_size len,
    const scripz_u8 * cls,
    scripz_u32 * stack,
    scripz_u32 * match
)
{
    scripz_size stack_index = 0;

    for (scripz_size i = 0; i < len; i++) match[i] = SCRIPZ_BIDI_SENTINEL;
    for (scripz_size i = 0; i < len; i++)
    {
        if (scripz__bidi_is_isolate_init((scripz__bidi_class)cls[i]))
        {
            stack[stack_index++] = (scripz_u32)i;
        }
        else if (cls[i] == scripz__bidi_class_pdi && stack_index > 0)
        {
            scripz_u32 p = stack[--stack_index];
            match[p] = (scripz_i32)i;
            match[i] = p;
        }
    }
}

static scripz_u32 scripz__paragraph_base_level(
    const scripz_size len,
    const scripz_u8 * cls,
    const scripz_u32 * match
)
{
    scripz_u32 base_level = 0;

    for (scripz_size i = 0; i < len; )
    {
        scripz__bidi_class c = cls[i];
        if (scripz__bidi_is_isolate_init(c))
        {
            i = match[i] != SCRIPZ_BIDI_SENTINEL ? match[i] : len;
            i++;
            continue;
        }
        if (c == scripz__bidi_class_l)
        {
            base_level = 0;
            break;
        }
        if (c == scripz__bidi_class_r || c == scripz__bidi_class_al)
        {
            base_level = 1;
            break;
        }

        i++;
    }

    return base_level;
}

static scripz_direction scripz__bidi_fsi_direction(
    const scripz_size len,
    const scripz_size i,
    const scripz_u8 * cls,
    const scripz_u32 * match
)
{
    const scripz_size end = (match[i] != SCRIPZ_BIDI_SENTINEL) ? match[i] : len;
    for (int k = i + 1; k < end; )
    {
        const scripz__bidi_class c = (scripz__bidi_class)cls[k];
        if (scripz__bidi_is_isolate_init(c)) { k = (match[k] != SCRIPZ_BIDI_SENTINEL ? match[k] : len) + 1; continue; }  // skip nested
        if (c == scripz__bidi_class_l) return scripz_direction_ltr;
        if (c == scripz__bidi_class_r || c == scripz__bidi_class_al) return scripz_direction_rtl;
        k++;
    }

    return scripz_direction_ltr;
}

static scripz__bidi_class scripz__bidi_uba_class(const scripz_u32 codepoint)
{
    switch (codepoint)
    {
        case 0x202A: return scripz__bidi_class_lre;
        case 0x202B: return scripz__bidi_class_rle;
        case 0x202C: return scripz__bidi_class_pdf;
        case 0x202D: return scripz__bidi_class_lro;
        case 0x202E: return scripz__bidi_class_rlo;
        case 0x2066: return scripz__bidi_class_lri;
        case 0x2067: return scripz__bidi_class_rli;
        case 0x2068: return scripz__bidi_class_fsi;
        case 0x2069: return scripz__bidi_class_pdi;
        case 0x000A:
        case 0x000D:
        case 0x001C:
        case 0x001D:
        case 0x001E:
        case 0x0085:
        case 0x2029: return scripz__bidi_class_b;
        case 0x0009:
        case 0x000B:
        case 0x001F: return scripz__bidi_class_s;
        case 0x000C:
        case 0x0020:
        case 0x1680:
        case 0x2028:
        case 0x205F:
        case 0x3000: return scripz__bidi_class_ws;
        default: break;
    }
    if (codepoint >= 0x2000 && codepoint <= 0x200A) return scripz__bidi_class_ws;

    switch (scripz__get_unicode_bidirectional_class(codepoint))
    {
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_L: return scripz__bidi_class_l;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_R: return scripz__bidi_class_r;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_AL: return scripz__bidi_class_al;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_EN: return scripz__bidi_class_en;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_ES: return scripz__bidi_class_es;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_ET: return scripz__bidi_class_et;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_AN: return scripz__bidi_class_an;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_CS: return scripz__bidi_class_cs;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_NSM: return scripz__bidi_class_nsm;
        case KBTS_UNICODE_BIDIRECTIONAL_CLASS_BN: return scripz__bidi_class_bn;
        default: return scripz__bidi_class_on;
    }
}

static void scripz__bidi_implicit_rules(
    scripz_u32 m,
    const scripz__bidi_class sos,
    const scripz__bidi_class eos,
    const scripz_i32 * const codepoint,
    const scripz_u32 * const index,
    const scripz_u8 * const original_nsm,
    scripz__bidi_bracket_pair * const bpairs,
    scripz_u8 * const level,
    scripz_u8 * const type
)
{
    // W1
    // NSM (non-spacing mark) changes to ON (other neutral) if the previous character is isolate initiator or PDI
    // NOTE: LRI/RLI/PDI collapsed to ON when processing explicit levels
    //
    // AL  NSM NSM → AL  AL  AL
    // sos NSM     → sos R
    // PDI NSM     → PDI ON
    //
    // NOTE: These two cases do not apply because of the IN collapse that happens as part of the explicit levels pass.
    //  LRI/RLI can only be at the same level in case of isolate overflow, in which case both the LRI/RLI and NSM get
    //  the directional override L/R of the override status if there is one, or ON if there is not.
    // LRI NSM     → LRI ON
    // RLI NSM     → RLI ON
    for (scripz_u32 i = 0; i < m; i++)
    {
        if (type[index[i]] == scripz__bidi_class_nsm)
        {
            type[index[i]] = (i == 0) ? sos : type[index[i - 1]];
        }
    }

    // W2
    // Change EN (european-number) to AN (arabic-number) if the last strong directional is AL (arabic-language)
    {
        scripz__bidi_class last = sos;
        for (scripz_u32 i = 0; i < m; i++)
        {
            const scripz__bidi_class t = type[index[i]];
            if (t == scripz__bidi_class_l || t == scripz__bidi_class_r || t == scripz__bidi_class_al)
            {
                last = t;
            }
            if (t == scripz__bidi_class_en && last == scripz__bidi_class_al)
            {
                type[index[i]] = scripz__bidi_class_an;
            }
        }
    }

    // W3
    // Change all AL (arabic-language) to R (strong right directional)
    for (scripz_u32 i = 0; i < m; i++)
    {
        if (type[index[i]] == scripz__bidi_class_al)
        {
            type[index[i]] = scripz__bidi_class_r;
        }
    }

    // W4
    // single ES (european-separator) between to EN (european-number) changes to an EN
    // single CS (common-separator) between two numbers of the same type changes to that type
    for (scripz_u32 i = 1; i + 1 < m; i++)
    {
        const scripz__bidi_class p = type[index[i - 1]];
        const scripz__bidi_class t = type[index[i]];
        const scripz__bidi_class q = type[index[i + 1]];

        if (t == scripz__bidi_class_es && p == scripz__bidi_class_en && q == scripz__bidi_class_en)
        {
            type[index[i]] = scripz__bidi_class_en;
        }
        else if (t == scripz__bidi_class_cs && p == q && (p == scripz__bidi_class_en || p == scripz__bidi_class_an))
        {
            type[index[i]] = p;
        }
    }

    // W5
    // ET (european terminator) adjacent to EN (european numbers) change to EN
    for (scripz_u32 i = 0; i < m;)
    {
        if (type[index[i]] == scripz__bidi_class_et)
        {
            scripz_u32 j = i;
            while (j < m && type[index[j]] == scripz__bidi_class_et) j++;
            const scripz_u32 before = (i > 0 && type[index[i - 1]] == scripz__bidi_class_en);
            const scripz_u32 after = (j < m && type[index[j]] == scripz__bidi_class_en);
            if (before || after)
            {
                for (scripz_u32 a = i; a < j; a++)
                {
                    type[index[a]] = scripz__bidi_class_en;
                }
            }
            i = j;
        }
        else
        {
            i++;
        }
    }

    // W6
    // remaining ES/ET/CS change to ON
    for (scripz_u32 i = 0; i < m; i++)
    {
        const scripz__bidi_class t = type[index[i]];
        if (t == scripz__bidi_class_es || t == scripz__bidi_class_et || t == scripz__bidi_class_cs)
        {
            type[index[i]] = scripz__bidi_class_on;
        }
    }

    // W7
    // EN change to L if last strong is L
    {
        scripz__bidi_class last = sos;
        for (scripz_u32 i = 0; i < m; i++)
        {
            const scripz__bidi_class t = type[index[i]];
            if (t == scripz__bidi_class_l || t == scripz__bidi_class_r)
            {
                last = t;
            }
            if (t == scripz__bidi_class_en && last == scripz__bidi_class_l)
            {
                type[index[i]] = scripz__bidi_class_l;
            }
        }
    }

    // N0
    // bracket pairs
    //
    // NOTE: we collapse NI classes to ON in the explicit levels pass,
    //  so checking `type[index[i]] != scripz__bidi_class_on` is equivalent
    //  to something like !is_in_class(type[index[i]]).
    {
        scripz__bidi_bracket bstack[SCRIPZ_BIDI_MAX_BRACKET_DEPTH];
        scripz_size bracket_index = 0;
        scripz_size pair_index = 0;

        // BD16
        // match bracket pairs with the sequence
        for (scripz_u32 i = 0; i < m; i++)
        {
            if (type[index[i]] != scripz__bidi_class_on) continue;
            scripz_u32 partner;
            scripz__bidi_bracket_kind bkind = scripz__bidi_get_bracket(codepoint[index[i]], &partner);

            if (bkind == scripz__bidi_bracket_kind_open)
            {
                if (bracket_index == SCRIPZ_BIDI_MAX_BRACKET_DEPTH) break;
                bstack[bracket_index] = (scripz__bidi_bracket){
                    .pos = i,
                    .canon = scripz__bidi_bracket_canon(codepoint[index[i]])
                };
                bracket_index++;
            }
            else if (bkind == scripz__bidi_bracket_kind_close)
            {
                scripz_u32 want = scripz__bidi_bracket_canon(partner);
                for (scripz_u32 t = bracket_index; t-- > 0;)
                {
                    if (bstack[t].canon == want)
                    {
                        bpairs[pair_index] = (scripz__bidi_bracket_pair){
                            .o = bstack[t].pos,
                            .c = i,
                        };
                        pair_index++;
                        bracket_index = t;
                        break;
                    }
                }
            }
        }

        // sort pairs by opening position
        for (scripz_u32 a = 0; a < pair_index; a++)
        {
            for (scripz_u32 b = a + 1; b < pair_index; b++)
            {
                if (bpairs[b].o < bpairs[a].o)
                {
                    scripz_u32 o = bpairs[a].o;
                    scripz_u32 c = bpairs[a].c;
                    bpairs[a] = bpairs[b];
                    bpairs[b].o = o;
                    bpairs[b].c = c;
                }
            }
        }

        const scripz_u32 e = (level[index[0]] & 1);
        for (scripz_u32 pi = 0; pi < pair_index; pi++)
        {
            const scripz_u32 ok = bpairs[pi].o;
            const scripz_u32 ck = bpairs[pi].c;
            scripz_bool found_e = scripz_false;
            scripz_bool found_o = scripz_false;

            for (scripz_u32 k = ok + 1; k < ck; k++)
            {
                const scripz__bidi_class t = type[index[k]];
                scripz_u32 s = (t == scripz__bidi_class_l) ?
                    0 :
                    (t == scripz__bidi_class_r || t == scripz__bidi_class_en || t == scripz__bidi_class_an) ? 1 : SCRIPZ_BIDI_SENTINEL;
                if (s == SCRIPZ_BIDI_SENTINEL) continue;
                if (s == e)
                {
                    found_e = scripz_true;
                    break;
                }
                found_o = scripz_true;
            }
            scripz_u32 dir = SCRIPZ_BIDI_SENTINEL;
            if (found_e)
            {
                dir = e;
            }
            else if (found_o)
            {
                scripz_u32 ctx = (sos == scripz__bidi_class_r) ? 1 : 0;
                for (scripz_u32 k = ok; k-- > 0;)
                {
                    scripz__bidi_class t = type[index[k]];
                    scripz_u32 s = (t == scripz__bidi_class_l) ?
                        0 :
                        (t == scripz__bidi_class_r || t == scripz__bidi_class_en || t == scripz__bidi_class_an) ? 1 : SCRIPZ_BIDI_SENTINEL;
                    if (s != SCRIPZ_BIDI_SENTINEL)
                    {
                        ctx = s;
                        break;
                    }
                }
                dir = (ctx != e) ? ctx : e;
            }
            if (dir != SCRIPZ_BIDI_SENTINEL)
            {
                const scripz__bidi_class d = dir ? scripz__bidi_class_r : scripz__bidi_class_l;
                type[index[ok]] = d;
                type[index[ck]] = d;

                for (scripz_u32 k = ok + 1; k < m && original_nsm[index[k]]; k++)
                {
                    type[index[k]] = d;
                }
                for (scripz_u32 k = ck + 1; k < m && original_nsm[index[k]]; k++)
                {
                    type[index[k]] = d;
                }
            }
        }
    }

    // N1/N2 - neutral runs
    // EN/AN - count as R for boundaries
    //
    // NOTE: we collapse NI classes to ON in the explicit levels pass,
    //  so checking `type[index[i]] != scripz__bidi_class_on` is equivalent
    //  to something like !is_in_class(type[index[i]]).
    for (scripz_u32 i = 0; i < m;)
    {
        if (type[index[i]] == scripz__bidi_class_on)
        {
            scripz_u32 j = i;
            while (j < m && type[index[j]] == scripz__bidi_class_on) j++;
            const scripz__bidi_class left = (i == 0) ? sos : type[index[i - 1]];
            const scripz__bidi_class right = (j == m) ? eos : type[index[j]];
            scripz_u32 ld = (left == scripz__bidi_class_l) ? 0 : 1;
            scripz_u32 rd = (right == scripz__bidi_class_l) ? 0 : 1;
            scripz_u32 dir = (ld == rd) ? ld : (level[index[i]] & 1);
            const scripz__bidi_class res = dir ? scripz__bidi_class_r : scripz__bidi_class_l;
            for (scripz_u32 a = i; a < j; a++) type[index[a]] = res;
            i = j;
        }
        else
        {
            i++;
        }
    }

    // I1/I2
    for (scripz_u32 i = 0; i < m; i++)
    {
        const scripz_u32 lv = level[index[i]];
        const scripz__bidi_class t = type[index[i]];
        if ((lv & 1) == 0)
        {
            if (t == scripz__bidi_class_r)
            {
                level[index[i]] = (scripz_u8)(lv + 1);
            }
            else if (t == scripz__bidi_class_an || t == scripz__bidi_class_en)
            {
                level[index[i]] = (scripz_u8)(lv + 2);
            }
        }
        else
        {
            if (t == scripz__bidi_class_l || t == scripz__bidi_class_en || t == scripz__bidi_class_an)
            {
                level[index[i]] = (scripz_u8)(lv + 1);
            }
        }
    }
}

static int scripz__bidi_next_odd(scripz_u32 l)  { return (l % 2) ? l + 2 : l + 1; }
static int scripz__bidi_next_even(scripz_u32 l) { return (l % 2) ? l + 1 : l + 2; }

static void scripz__bidi_resolve(
    const scripz_size codepoints_len,
    const scripz_direction paragraph_direction,
    scripz__bidi_buffers * const bidi,
    scripz_u8 * const out_base_level
)
{
    // determine bidi class for each codepoint
    // bidi->cls will remain the original class
    // bidi->type is the mutating class
    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        bidi->cls[i] = scripz__bidi_uba_class(bidi->codepoint[i]);
    }

    // determine isolate open/close matches
    scripz__bidi_bd9_match(
        codepoints_len,
        bidi->cls,
        bidi->index,
        bidi->match
    );

    // store the original non-spacing mark class
    // TODO: we (maybe) can get rid of this and just text bidi->cls[i] == scripz__bidi_class_nsm
    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        bidi->original_nsm[i] = (scripz_u8)(bidi->cls[i] == scripz__bidi_class_nsm);
    }

    // determine the paragraph base level
    scripz_u8 base_level;
    switch (paragraph_direction)
    {
        case scripz_direction_none:
        {
            // no direction given, use the first strong directional character
            // that is not contained within an isolate
            base_level = scripz__paragraph_base_level(
                codepoints_len,
                bidi->cls,
                bidi->match
            );
        } break;
        case scripz_direction_ltr:
        {
            base_level = 0;
        } break;
        case scripz_direction_rtl:
        {
            base_level = 1;
        } break;
        default: SCRIPZ_PANIC("invalid paragraph direction");
    }
    *out_base_level = base_level;

    // the rest of this function is responsible for determining
    // explicit levels and directions (X1-X10)
    //
    // the end result of this code is to determine runs of codepoints
    // that are at different levels. increasing levels mean more deeply-nested.
    //
    // even levels are left-to-right runs, odd levels are right-to-left
    //
    //  See: https://unicode.org/reports/tr9/ for full documentation

    // X1: initialize paragraph state
    // This is known as the directional status
    // PREVIOUS direction status is the status at current_depth - 1
    scripz__bidi_state status[SCRIPZ_BIDI_MAX_DEPTH + 2];
    scripz_size state_index = 0;
    status[state_index] = (scripz__bidi_state){
        .level = base_level,
        .override = scripz__bidi_class_on,
        .isolate = 0,
    };
    state_index++;

    scripz_u32 overflow_embedding_n = 0;
    scripz_u32 overflow_isolate_n = 0;
    scripz_u32 valid_isolate_n = 0;


    // NOTE: on NI classes: B, S, WS, ON, FSI, LRI, RLI, PDI.
    // S, WS, ON, FSI, LRI, RLI, PDI are collapsed into ON at this step,
    //  unless they are in directional override, in which case they collapse
    //  to L/R. B resets override state and collapses to ON.
    // This avoids having a helper function like is_ni() to compare
    //  against those classes.
    // For W1-W7, N0-N2, and I1-I2 this works fine because all of those
    //  classes are treated the same or aren't relevant. W1, N0, N1, N2 are
    //  the relevant rules here.
    // L1 uses the original cls classes.
    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        scripz__bidi_class c = bidi->cls[i];
        switch (c)
        {
            case scripz__bidi_class_rle:
            case scripz__bidi_class_lre:
            case scripz__bidi_class_rlo:
            case scripz__bidi_class_lro:
            {
                // X2, X3 - explicit embeddings
                // X4, X5 - explicit overrides

                bidi->removed[i] = 1; // X9
                bidi->type[i] = scripz__bidi_class_on;
                bidi->emb[i] = (scripz_u8)status[state_index - 1].level;
                const scripz_u32 next_level = (c == scripz__bidi_class_rle || c == scripz__bidi_class_rlo) ?
                    scripz__bidi_next_odd(status[state_index - 1].level) :
                    scripz__bidi_next_even(status[state_index - 1].level);
                scripz__bidi_class override = (c == scripz__bidi_class_rlo) ?
                    scripz__bidi_class_r :
                    (c == scripz__bidi_class_lro ? scripz__bidi_class_l : scripz__bidi_class_on);
                if (next_level <= SCRIPZ_BIDI_MAX_DEPTH && overflow_isolate_n == 0 && overflow_embedding_n == 0)
                {
                    status[state_index] = (scripz__bidi_state){
                        .level = next_level,
                        .override = override,
                        .isolate = 0
                    };
                    state_index++;
                }
                else if (overflow_isolate_n == 0)
                {
                    overflow_embedding_n++;
                }
            } break;

            case scripz__bidi_class_rli:
            case scripz__bidi_class_lri:
            case scripz__bidi_class_fsi:
            {
                // X5a, X5b, X5c - isolates
                bidi->removed[i] = 0; // X9
                bidi->emb[i] = (scripz_u8)status[state_index - 1].level;
                bidi->type[i] = status[state_index - 1].override;
                const scripz__bidi_class kind = (c == scripz__bidi_class_fsi) ?
                    (scripz__bidi_fsi_direction(codepoints_len, i, bidi->cls, bidi->match) == scripz_direction_rtl ? scripz__bidi_class_rli : scripz__bidi_class_lri) : c;
                const scripz_u32 next_level = (kind == scripz__bidi_class_rli) ?
                    scripz__bidi_next_odd(status[state_index - 1].level) :
                    scripz__bidi_next_even(status[state_index - 1].level);
                if (next_level <= SCRIPZ_BIDI_MAX_DEPTH && overflow_isolate_n == 0 && overflow_embedding_n == 0)
                {
                    valid_isolate_n++;
                    status[state_index] = (scripz__bidi_state){
                        .level = next_level,
                        .override = scripz__bidi_class_on,
                        .isolate = 1,
                    };
                    state_index++;
                }
                else
                {
                    overflow_isolate_n++;
                }
            } break;

            case scripz__bidi_class_pdi:
            {
                // X6a
                if (overflow_isolate_n > 0)
                {
                    overflow_isolate_n--;
                }
                else if (valid_isolate_n == 0) { }
                else
                {
                    overflow_embedding_n = 0;
                    while (!status[state_index - 1].isolate)
                    {
                        state_index--;
                    }
                    state_index--;
                    valid_isolate_n--;
                }
                bidi->removed[i] = 0;
                bidi->emb[i] = (scripz_u8)status[state_index - 1].level;
                bidi->type[i] = (status[state_index - 1].override != scripz__bidi_class_on) ?
                    status[state_index - 1].override :
                    scripz__bidi_class_on;
            } break;

            case scripz__bidi_class_pdf:
            {
                // X7
                bidi->removed[i] = 1;
                bidi->type[i] = scripz__bidi_class_on;
                bidi->emb[i] = (scripz_u8)status[state_index - 1].level;
                if (overflow_isolate_n > 0) { }
                else if (overflow_embedding_n > 0)
                {
                    overflow_embedding_n--;
                }
                else if (state_index >= 2 && !status[state_index - 1].isolate)
                {
                    state_index--;
                }
            } break;

            case scripz__bidi_class_b:
            {
                // X8
                state_index = 1;
                overflow_embedding_n = 0;
                overflow_isolate_n = 0;
                valid_isolate_n = 0;
                bidi->removed[i] = 0;
                bidi->type[i] = scripz__bidi_class_on;
                bidi->emb[i] = (scripz_u8)base_level;
            } break;

            case scripz__bidi_class_bn:
            {
                // X9
                bidi->removed[i] = 1;
                bidi->type[i] = scripz__bidi_class_on;
                bidi->emb[i] = (scripz_u8)status[state_index - 1].level;
            } break;

            default:
            {
                // X6

                bidi->removed[i] = 0; // X9
                bidi->emb[i] = (scripz_u8)status[state_index - 1].level;
                const scripz__bidi_class base_type =
                    (c == scripz__bidi_class_l ||
                    c == scripz__bidi_class_r ||
                    c == scripz__bidi_class_al ||
                    c == scripz__bidi_class_en ||
                    c == scripz__bidi_class_es ||
                    c == scripz__bidi_class_et ||
                    c == scripz__bidi_class_an ||
                    c == scripz__bidi_class_cs ||
                    c == scripz__bidi_class_nsm
                ) ? c: scripz__bidi_class_on;

                bidi->type[i] = (status[state_index - 1].override != scripz__bidi_class_on) ? status[state_index - 1].override : base_type;
            } break;
        }
    }

    // the remaining code is for X10, applying rules W1-W7, N0-N2, and I1-I2 to each isolating run sequence
    for (scripz_size i = 0; i < codepoints_len; i++) bidi->level[i] = bidi->emb[i];

    scripz_u32 run_count = 0;
    for (scripz_size i = 0; i < codepoints_len; i++) bidi->run_at[i] = SCRIPZ_BIDI_SENTINEL;
    for (scripz_size i = 0; i < codepoints_len;)
    {
        if (bidi->removed[i]) {
            i++;
            continue;
        }
        const scripz_u8 level = bidi->emb[i];
        const scripz_size first = i;
        scripz_size last = i;
        scripz_size j = i;

        while (j < codepoints_len)
        {
            if (bidi->removed[j])
            {
                j++;
                continue;
            }

            if (bidi->emb[j] != level) break;
            last = j;
            j++;
        }
        bidi->run_at[first] = run_count;
        bidi->run_first[run_count] = first;
        bidi->run_last[run_count] = last;
        run_count++;
        i = j;
    }

    for (scripz_u32 r = 0; r < run_count; r++)
    {
        const scripz_u32 fc = bidi->run_first[r];
        if (bidi->cls[fc] == scripz__bidi_class_pdi && bidi->match[fc] != SCRIPZ_BIDI_SENTINEL) continue;

        scripz_u32 m = 0;
        scripz_u32 cur = r;
        const scripz_u32 seq_first = bidi->run_first[r];
        scripz_u32 seq_last = bidi->run_last[r];

        while (true)
        {
            for (scripz_u32 p = bidi->run_first[cur]; p <= bidi->run_last[cur]; p++)
            {
                if (!bidi->removed[p]) bidi->index[m++] = p;
            }
            seq_last = bidi->run_last[cur];
            const scripz_u32 lc = bidi->run_last[cur];

            if (
                scripz__bidi_is_isolate_init((scripz__bidi_class)bidi->cls[lc]) &&
                (bidi->match[lc] != SCRIPZ_BIDI_SENTINEL) &&
                (bidi->run_at[bidi->match[lc]] != SCRIPZ_BIDI_SENTINEL)
            )
            {
                cur = bidi->run_at[bidi->match[lc]];
                continue;
            }

            break;
        }

        scripz_u32 previous_level = base_level;
        for (scripz_u32 k = seq_first; k-- > 0;)
        {
            if (!bidi->removed[k])
            {
                previous_level = bidi->emb[k];
                break;
            }
        }

        scripz_u32 next_level;
        if (scripz__bidi_is_isolate_init((scripz__bidi_class)bidi->cls[seq_last]) && bidi->match[seq_last] == SCRIPZ_BIDI_SENTINEL)
        {
            next_level = base_level;
        }
        else
        {
            next_level = base_level;
            for (scripz_u32 k = seq_last + 1; k < codepoints_len; k++)
            {
                if (!bidi->removed[k])
                {
                    next_level = bidi->emb[k];
                    break;
                }
            }
        }

        const scripz_u32 fl = bidi->emb[seq_first];
        const scripz_u32 ll = bidi->emb[seq_last];
        const scripz_u32 soslev = fl > previous_level ? fl : previous_level;
        const scripz_u32 eoslev = ll > next_level ? ll : next_level;
        const scripz__bidi_class sos = (soslev & 1) ? scripz__bidi_class_r : scripz__bidi_class_l;
        const scripz__bidi_class eos = (eoslev & 1) ? scripz__bidi_class_r : scripz__bidi_class_l;

        scripz__bidi_implicit_rules(
            m,
            sos,
            eos,
            bidi->codepoint,
            bidi->index,
            bidi->original_nsm,
            bidi->bpairs,
            bidi->level,
            bidi->type
        );
    }

    {
        scripz_bool reset = scripz_true;
        for (scripz_size i = codepoints_len; i-- > 0;)
        {
            if (bidi->removed[i]) continue;
            const scripz__bidi_class c = bidi->cls[i];
            if (c == scripz__bidi_class_s || c == scripz__bidi_class_b)
            {
                bidi->level[i] = (scripz_u8)base_level;
                reset = scripz_true;
            }
            else if (c == scripz__bidi_class_ws || scripz__bidi_is_isolate_init(c))
            {
                if (reset) bidi->level[i] = (scripz_u8)base_level;
            }
            else
            {
                reset = scripz_false;
            }
        }
    }
}

static void scripz__bidi_resolve_utf8(
    const scripz_size utf8_len,
    const scripz_u8 * const utf8,
    const scripz_direction paragraph_direction,
    scripz__bidi_buffers * const bidi,
    scripz_u8 * const out_base_level
)
{
    // transform utf-8 into unicode codepoints
    scripz_size codepoints_len = 0;
    for (scripz_size bytes = 0; bytes < utf8_len; codepoints_len++)
    {
        const kbts_decode d = kbts_DecodeUtf8((const char *)(utf8 + bytes), utf8_len - bytes);
        bidi->codepoint[codepoints_len] = d.Codepoint;
        bidi->byte_offset[codepoints_len] = bytes;
        bytes += d.SourceCharactersConsumed;
    }
    bidi->codepoints_len = codepoints_len;

    // detect break flags and script changes on codepoints
    // this is needed later when we run our own manual shaping runs to feed script setting
    // direction setting will come from bidi->level
    const kbts_direction kdir = scripz__kbts_direction_from_scripz(paragraph_direction);
    kbts_break_state break_state = (kbts_break_state){0};
    kbts_BreakBegin(&break_state, kdir, KBTS_JAPANESE_LINE_BREAK_STYLE_LOOSE, KBTS_BREAK_CONFIG_FLAG_NONE);
    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        bidi->break_flags[i] = 0;
    }
    kbts_break brk = (kbts_break){0};
    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        kbts_BreakAddCodepoint(&break_state, bidi->codepoint[i], 1, (i + 1 == codepoints_len));

        while (kbts_Break(&break_state, &brk))
        {
            bidi->break_flags[brk.Position] |= (kbts_break_flags)brk.Flags;
            if (brk.Flags & KBTS_BREAK_FLAG_SCRIPT)
            {
                bidi->scripts[brk.Position] = brk.Script;
            }
        }
    }
    kbts_script current_script = KBTS_SCRIPT_DONT_KNOW;
    for (scripz_size i = 0; i < codepoints_len; i++)
    {
        if (bidi->break_flags[i] & KBTS_BREAK_FLAG_SCRIPT)
        {
            current_script = bidi->scripts[i];
        }

        bidi->scripts[i] = current_script;
    }

    // resolve bidi levels
    return scripz__bidi_resolve(
        codepoints_len,
        paragraph_direction,
        bidi,
        out_base_level
    );
}

static const scripz__bidi_bracket_entry scripz__bidi_brackets[] = {
    { 0x0028, 0x0029, scripz__bidi_bracket_kind_open },
    { 0x0029, 0x0028, scripz__bidi_bracket_kind_close },
    { 0x005B, 0x005D, scripz__bidi_bracket_kind_open },
    { 0x005D, 0x005B, scripz__bidi_bracket_kind_close },
    { 0x007B, 0x007D, scripz__bidi_bracket_kind_open },
    { 0x007D, 0x007B, scripz__bidi_bracket_kind_close },
    { 0x0F3A, 0x0F3B, scripz__bidi_bracket_kind_open },
    { 0x0F3B, 0x0F3A, scripz__bidi_bracket_kind_close },
    { 0x0F3C, 0x0F3D, scripz__bidi_bracket_kind_open },
    { 0x0F3D, 0x0F3C, scripz__bidi_bracket_kind_close },
    { 0x169B, 0x169C, scripz__bidi_bracket_kind_open },
    { 0x169C, 0x169B, scripz__bidi_bracket_kind_close },
    { 0x2045, 0x2046, scripz__bidi_bracket_kind_open },
    { 0x2046, 0x2045, scripz__bidi_bracket_kind_close },
    { 0x207D, 0x207E, scripz__bidi_bracket_kind_open },
    { 0x207E, 0x207D, scripz__bidi_bracket_kind_close },
    { 0x208D, 0x208E, scripz__bidi_bracket_kind_open },
    { 0x208E, 0x208D, scripz__bidi_bracket_kind_close },
    { 0x2308, 0x2309, scripz__bidi_bracket_kind_open },
    { 0x2309, 0x2308, scripz__bidi_bracket_kind_close },
    { 0x230A, 0x230B, scripz__bidi_bracket_kind_open },
    { 0x230B, 0x230A, scripz__bidi_bracket_kind_close },
    { 0x2329, 0x232A, scripz__bidi_bracket_kind_open },
    { 0x232A, 0x2329, scripz__bidi_bracket_kind_close },
    { 0x2768, 0x2769, scripz__bidi_bracket_kind_open },
    { 0x2769, 0x2768, scripz__bidi_bracket_kind_close },
    { 0x276A, 0x276B, scripz__bidi_bracket_kind_open },
    { 0x276B, 0x276A, scripz__bidi_bracket_kind_close },
    { 0x276C, 0x276D, scripz__bidi_bracket_kind_open },
    { 0x276D, 0x276C, scripz__bidi_bracket_kind_close },
    { 0x276E, 0x276F, scripz__bidi_bracket_kind_open },
    { 0x276F, 0x276E, scripz__bidi_bracket_kind_close },
    { 0x2770, 0x2771, scripz__bidi_bracket_kind_open },
    { 0x2771, 0x2770, scripz__bidi_bracket_kind_close },
    { 0x2772, 0x2773, scripz__bidi_bracket_kind_open },
    { 0x2773, 0x2772, scripz__bidi_bracket_kind_close },
    { 0x2774, 0x2775, scripz__bidi_bracket_kind_open },
    { 0x2775, 0x2774, scripz__bidi_bracket_kind_close },
    { 0x27C5, 0x27C6, scripz__bidi_bracket_kind_open },
    { 0x27C6, 0x27C5, scripz__bidi_bracket_kind_close },
    { 0x27E6, 0x27E7, scripz__bidi_bracket_kind_open },
    { 0x27E7, 0x27E6, scripz__bidi_bracket_kind_close },
    { 0x27E8, 0x27E9, scripz__bidi_bracket_kind_open },
    { 0x27E9, 0x27E8, scripz__bidi_bracket_kind_close },
    { 0x27EA, 0x27EB, scripz__bidi_bracket_kind_open },
    { 0x27EB, 0x27EA, scripz__bidi_bracket_kind_close },
    { 0x27EC, 0x27ED, scripz__bidi_bracket_kind_open },
    { 0x27ED, 0x27EC, scripz__bidi_bracket_kind_close },
    { 0x27EE, 0x27EF, scripz__bidi_bracket_kind_open },
    { 0x27EF, 0x27EE, scripz__bidi_bracket_kind_close },
    { 0x2983, 0x2984, scripz__bidi_bracket_kind_open },
    { 0x2984, 0x2983, scripz__bidi_bracket_kind_close },
    { 0x2985, 0x2986, scripz__bidi_bracket_kind_open },
    { 0x2986, 0x2985, scripz__bidi_bracket_kind_close },
    { 0x2987, 0x2988, scripz__bidi_bracket_kind_open },
    { 0x2988, 0x2987, scripz__bidi_bracket_kind_close },
    { 0x2989, 0x298A, scripz__bidi_bracket_kind_open },
    { 0x298A, 0x2989, scripz__bidi_bracket_kind_close },
    { 0x298B, 0x298C, scripz__bidi_bracket_kind_open },
    { 0x298C, 0x298B, scripz__bidi_bracket_kind_close },
    { 0x298D, 0x2990, scripz__bidi_bracket_kind_open },
    { 0x298E, 0x298F, scripz__bidi_bracket_kind_close },
    { 0x298F, 0x298E, scripz__bidi_bracket_kind_open },
    { 0x2990, 0x298D, scripz__bidi_bracket_kind_close },
    { 0x2991, 0x2992, scripz__bidi_bracket_kind_open },
    { 0x2992, 0x2991, scripz__bidi_bracket_kind_close },
    { 0x2993, 0x2994, scripz__bidi_bracket_kind_open },
    { 0x2994, 0x2993, scripz__bidi_bracket_kind_close },
    { 0x2995, 0x2996, scripz__bidi_bracket_kind_open },
    { 0x2996, 0x2995, scripz__bidi_bracket_kind_close },
    { 0x2997, 0x2998, scripz__bidi_bracket_kind_open },
    { 0x2998, 0x2997, scripz__bidi_bracket_kind_close },
    { 0x29D8, 0x29D9, scripz__bidi_bracket_kind_open },
    { 0x29D9, 0x29D8, scripz__bidi_bracket_kind_close },
    { 0x29DA, 0x29DB, scripz__bidi_bracket_kind_open },
    { 0x29DB, 0x29DA, scripz__bidi_bracket_kind_close },
    { 0x29FC, 0x29FD, scripz__bidi_bracket_kind_open },
    { 0x29FD, 0x29FC, scripz__bidi_bracket_kind_close },
    { 0x2E22, 0x2E23, scripz__bidi_bracket_kind_open },
    { 0x2E23, 0x2E22, scripz__bidi_bracket_kind_close },
    { 0x2E24, 0x2E25, scripz__bidi_bracket_kind_open },
    { 0x2E25, 0x2E24, scripz__bidi_bracket_kind_close },
    { 0x2E26, 0x2E27, scripz__bidi_bracket_kind_open },
    { 0x2E27, 0x2E26, scripz__bidi_bracket_kind_close },
    { 0x2E28, 0x2E29, scripz__bidi_bracket_kind_open },
    { 0x2E29, 0x2E28, scripz__bidi_bracket_kind_close },
    { 0x2E55, 0x2E56, scripz__bidi_bracket_kind_open },
    { 0x2E56, 0x2E55, scripz__bidi_bracket_kind_close },
    { 0x2E57, 0x2E58, scripz__bidi_bracket_kind_open },
    { 0x2E58, 0x2E57, scripz__bidi_bracket_kind_close },
    { 0x2E59, 0x2E5A, scripz__bidi_bracket_kind_open },
    { 0x2E5A, 0x2E59, scripz__bidi_bracket_kind_close },
    { 0x2E5B, 0x2E5C, scripz__bidi_bracket_kind_open },
    { 0x2E5C, 0x2E5B, scripz__bidi_bracket_kind_close },
    { 0x3008, 0x3009, scripz__bidi_bracket_kind_open },
    { 0x3009, 0x3008, scripz__bidi_bracket_kind_close },
    { 0x300A, 0x300B, scripz__bidi_bracket_kind_open },
    { 0x300B, 0x300A, scripz__bidi_bracket_kind_close },
    { 0x300C, 0x300D, scripz__bidi_bracket_kind_open },
    { 0x300D, 0x300C, scripz__bidi_bracket_kind_close },
    { 0x300E, 0x300F, scripz__bidi_bracket_kind_open },
    { 0x300F, 0x300E, scripz__bidi_bracket_kind_close },
    { 0x3010, 0x3011, scripz__bidi_bracket_kind_open },
    { 0x3011, 0x3010, scripz__bidi_bracket_kind_close },
    { 0x3014, 0x3015, scripz__bidi_bracket_kind_open },
    { 0x3015, 0x3014, scripz__bidi_bracket_kind_close },
    { 0x3016, 0x3017, scripz__bidi_bracket_kind_open },
    { 0x3017, 0x3016, scripz__bidi_bracket_kind_close },
    { 0x3018, 0x3019, scripz__bidi_bracket_kind_open },
    { 0x3019, 0x3018, scripz__bidi_bracket_kind_close },
    { 0x301A, 0x301B, scripz__bidi_bracket_kind_open },
    { 0x301B, 0x301A, scripz__bidi_bracket_kind_close },
    { 0xFE59, 0xFE5A, scripz__bidi_bracket_kind_open },
    { 0xFE5A, 0xFE59, scripz__bidi_bracket_kind_close },
    { 0xFE5B, 0xFE5C, scripz__bidi_bracket_kind_open },
    { 0xFE5C, 0xFE5B, scripz__bidi_bracket_kind_close },
    { 0xFE5D, 0xFE5E, scripz__bidi_bracket_kind_open },
    { 0xFE5E, 0xFE5D, scripz__bidi_bracket_kind_close },
    { 0xFF08, 0xFF09, scripz__bidi_bracket_kind_open },
    { 0xFF09, 0xFF08, scripz__bidi_bracket_kind_close },
    { 0xFF3B, 0xFF3D, scripz__bidi_bracket_kind_open },
    { 0xFF3D, 0xFF3B, scripz__bidi_bracket_kind_close },
    { 0xFF5B, 0xFF5D, scripz__bidi_bracket_kind_open },
    { 0xFF5D, 0xFF5B, scripz__bidi_bracket_kind_close },
    { 0xFF5F, 0xFF60, scripz__bidi_bracket_kind_open },
    { 0xFF60, 0xFF5F, scripz__bidi_bracket_kind_close },
    { 0xFF62, 0xFF63, scripz__bidi_bracket_kind_open },
    { 0xFF63, 0xFF62, scripz__bidi_bracket_kind_close },
};

static const scripz_size scripz__bidi_brackets_len = sizeof(scripz__bidi_brackets) / sizeof(scripz__bidi_bracket_entry);

// NOTE: these data tables are taken directly from kb_text_shape.h
//  if kbts exposes kbts__GetUnicodeBidirectionalClass publicly in the future, just use that instead
//  and get rid of everything below this comment

static kbts_u8 scripz__unitcode_bidirectional_class_page_indices[8193] = {
  0,1,2,2,2,3,4,5,2,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,
  29,30,2,2,31,32,33,34,35,2,2,2,2,36,37,38,39,40,41,42,43,44,45,46,47,48,2,49,2,2,50,51,
  52,53,54,55,56,57,58,59,57,60,57,57,57,61,57,57,2,2,57,57,57,57,57,57,2,62,63,64,57,57,57,57,
  65,66,67,68,69,70,71,72,73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,74,73,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,75,
  2,2,2,2,2,2,2,2,2,76,2,2,77,78,79,80,81,82,83,84,85,86,87,88,73,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,89,73,57,57,57,57,57,75,90,73,57,57,57,57,57,57,75,
  73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,75,2,2,91,92,93,94,95,95,96,97,98,99,100,101,
  102,103,104,105,57,106,107,108,2,109,110,111,2,2,112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,127,128,129,
  130,131,132,133,134,135,136,137,138,139,57,140,141,142,143,57,144,145,146,147,148,149,150,151,152,153,154,155,57,156,157,158,
  2,2,2,2,2,2,2,159,2,2,160,2,2,161,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,162,
  2,2,2,2,2,2,2,2,163,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,103,2,2,2,2,164,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,165,57,57,57,57,57,57,57,57,57,57,57,57,57,2,2,2,2,166,167,168,169,57,57,170,57,171,172,173,174,
  73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,75,2,2,2,2,2,2,2,2,2,175,176,177,73,57,57,57,
  57,57,57,178,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,179,
  2,2,180,2,2,181,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,182,183,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,184,57,57,57,57,185,186,
  2,187,188,189,190,191,192,57,193,194,195,2,2,196,197,198,2,2,2,2,199,200,57,57,57,57,57,57,57,57,2,201,
  202,203,204,57,57,205,57,57,57,206,57,207,57,208,57,209,210,211,212,57,57,57,57,57,213,214,215,57,216,217,57,57,
  57,57,218,219,220,57,57,57,57,57,57,57,57,57,57,221,57,57,57,57,57,57,57,222,57,57,57,57,57,57,57,57,
  73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,223,73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,224,57,225,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,226,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,227,57,57,57,57,228,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,2,2,2,2,229,57,57,57,57,57,57,57,57,57,57,57,
  73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,230,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,231,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,232,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,74,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  233,57,234,235,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  73,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,
  57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,57,236,
  73,
};

static kbts_u8 scripz__unitcode_bidirectional_class_data[30336] = {
  1,1,1,1,1,1,1,1,1,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,9,9,9,0,0,0,0,0,8,10,8,10,10,7,7,7,7,7,7,7,7,7,7,10,0,0,0,0,0,
  0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,1,
  1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,10,0,9,9,9,9,0,0,0,0,2,0,0,1,0,0,9,9,7,7,0,2,0,0,0,7,2,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,
  2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,2,2,2,2,0,0,2,2,0,0,2,2,2,2,0,2,
  0,0,0,0,0,0,2,0,2,2,2,0,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,
  2,2,2,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,0,2,2,0,0,9,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,3,4,
  3,4,4,3,4,4,3,4,4,4,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,
  6,6,6,6,6,6,0,0,5,9,9,5,10,5,0,0,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,6,6,6,6,6,6,6,6,6,6,9,6,6,5,5,5,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,6,0,4,4,4,4,4,4,5,5,4,4,0,4,4,4,4,5,5,7,7,7,7,7,7,7,7,7,7,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,5,5,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,4,4,4,4,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,4,4,3,3,0,0,0,0,3,0,0,4,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,4,3,4,4,4,4,4,4,4,4,4,3,4,4,4,3,4,4,4,4,4,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,4,0,0,3,0,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,6,6,0,0,0,0,0,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,6,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,2,2,2,
  2,4,4,4,4,4,4,4,4,2,2,2,2,4,2,2,2,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,4,2,2,0,2,2,2,2,2,2,2,2,0,0,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,0,0,0,2,2,2,2,0,0,4,2,2,2,
  2,4,4,4,4,0,0,2,2,0,0,2,2,4,2,0,0,0,0,0,0,0,0,2,0,0,0,0,2,2,0,2,2,2,4,4,0,0,2,2,2,2,2,2,2,2,2,2,2,2,9,9,2,2,2,2,2,2,2,9,2,2,4,0,
  0,4,4,2,0,2,2,2,2,2,2,0,0,0,0,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,2,2,0,2,2,0,0,4,0,2,2,
  2,4,4,0,0,0,0,4,4,0,0,4,4,4,0,0,0,4,0,0,0,0,0,0,0,2,2,2,2,0,2,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,4,2,0,0,0,0,0,0,0,0,0,
  0,4,4,2,0,2,2,2,2,2,2,2,2,2,0,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,0,0,4,2,2,2,
  2,4,4,4,4,4,0,4,4,2,0,2,2,4,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,4,4,0,0,2,2,2,2,2,2,2,2,2,2,2,9,0,0,0,0,0,0,0,2,4,4,4,4,4,4,
  0,4,2,2,0,2,2,2,2,2,2,2,2,0,0,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,0,0,4,2,2,4,
  2,4,4,4,4,0,0,2,2,0,0,2,2,4,0,0,0,0,0,4,4,4,4,2,0,0,0,0,2,2,0,2,2,2,4,4,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,
  0,0,4,2,0,2,2,2,2,2,2,0,0,0,2,2,2,0,2,2,2,2,0,0,0,2,2,0,2,0,2,2,0,0,0,2,2,0,0,0,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,
  4,2,2,0,0,0,2,2,2,0,2,2,2,4,0,0,2,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,9,0,0,0,0,0,0,
  4,2,2,2,4,2,2,2,2,2,2,2,2,0,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,2,4,4,
  4,2,2,2,2,0,4,4,4,0,4,4,4,4,0,0,0,0,0,0,0,4,4,0,2,2,2,0,2,2,0,0,2,2,4,4,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,2,
  2,4,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,0,0,4,2,2,2,
  2,2,2,2,2,0,2,2,2,0,2,2,4,4,0,0,0,0,0,0,0,2,2,0,0,0,0,0,2,2,2,0,2,2,4,4,0,0,2,2,2,2,2,2,2,2,2,2,0,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,
  4,4,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,
  2,4,4,4,4,0,2,2,2,0,2,2,2,4,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  0,4,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,0,2,0,0,
  2,2,2,2,2,2,2,0,0,0,4,0,0,0,0,2,2,2,4,4,4,0,4,0,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,0,0,0,0,0,0,0,0,0,0,0,
  0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,4,4,4,4,4,4,4,0,0,0,0,9,
  2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,2,2,0,2,0,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,0,2,2,2,2,2,2,2,2,2,2,4,2,2,4,4,4,4,4,4,4,4,4,2,0,0,
  2,2,2,2,2,0,2,0,4,4,4,4,4,4,4,0,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,2,4,0,0,0,0,2,2,
  2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,2,
  4,4,4,4,4,2,4,4,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,4,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,2,2,
  2,2,2,2,2,2,4,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,4,4,4,4,4,4,2,4,4,2,2,4,4,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,
  2,2,4,2,2,4,4,2,2,2,2,2,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,0,2,0,0,0,0,0,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,0,2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,0,
  2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,
  0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,2,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,0,4,4,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,4,4,4,4,4,4,4,2,2,
  2,2,2,2,2,2,4,2,2,4,4,4,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,9,2,4,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,4,4,4,1,4,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,
  2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,4,4,4,2,2,2,2,4,4,2,2,2,0,0,0,0,2,2,4,2,2,2,2,2,2,4,4,4,0,0,0,0,
  0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,4,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,4,4,4,4,4,4,0,4,2,4,2,2,4,4,4,4,4,4,4,4,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,0,0,4,
  2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,4,4,4,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,
  4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,4,4,2,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,4,2,2,2,4,2,4,4,4,2,2,0,0,0,0,0,0,0,0,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,2,2,4,4,0,0,0,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,
  2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,4,4,4,2,4,4,4,4,4,4,4,4,4,4,4,4,4,2,4,4,4,4,4,4,4,2,2,2,2,4,2,2,2,2,2,2,4,2,2,2,4,4,2,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,0,2,0,2,0,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,0,
  0,0,2,2,2,0,2,2,2,2,2,2,2,0,0,0,2,2,2,2,0,0,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,0,2,2,2,2,2,2,2,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,1,1,1,2,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,10,9,9,9,9,9,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,10,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,0,0,0,0,0,1,1,1,1,1,1,7,2,0,0,7,7,7,7,7,7,8,8,0,0,0,2,
  7,7,7,7,7,7,7,7,7,7,8,8,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,
  9,9,9,9,9,0,0,0,0,0,0,0,0,0,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,2,0,0,0,0,2,0,0,2,2,2,2,2,2,2,2,2,2,0,2,0,0,0,2,2,2,2,2,0,0,0,0,0,0,2,0,2,0,2,0,2,2,2,2,9,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,
  0,0,0,0,0,2,2,2,2,2,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,8,9,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,4,4,4,2,2,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,0,0,0,0,0,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,
  2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  0,0,0,0,0,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,0,2,2,2,2,2,0,0,2,2,2,2,2,0,0,0,
  0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,4,0,0,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,
  0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,
  2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,0,4,4,4,4,4,4,4,4,4,4,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,4,2,2,2,4,2,2,2,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,0,0,0,0,4,0,0,0,2,2,2,2,2,2,2,2,9,9,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,4,4,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,4,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,4,2,2,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,
  4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,4,4,4,4,2,2,4,4,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,2,2,4,4,2,2,4,4,0,0,0,0,0,0,0,0,0,
  2,2,2,4,2,2,2,2,2,2,2,2,4,2,0,0,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,4,4,2,2,4,4,2,2,2,2,2,4,4,
  2,4,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,4,0,0,0,0,0,0,0,0,0,
  0,2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,4,2,2,2,2,4,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,
  2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,0,0,0,0,0,3,4,3,3,3,3,3,3,3,3,3,3,8,3,3,3,3,3,3,3,3,3,3,3,3,3,0,3,3,3,3,3,0,3,0,
  3,3,0,3,3,0,3,3,3,3,3,3,3,3,3,3,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,10,0,10,0,0,10,0,0,0,0,0,0,0,0,0,9,0,0,8,8,0,0,0,0,0,9,9,0,0,0,0,0,5,5,5,5,5,0,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,1,
  0,0,0,9,9,9,0,0,0,0,0,8,10,8,10,10,7,7,7,7,7,7,7,7,7,7,10,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,
  0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,
  0,0,2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,2,2,2,2,2,2,0,0,2,2,2,0,0,0,9,9,0,0,0,9,9,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,0,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,
  2,0,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,0,0,3,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,3,3,0,0,0,3,0,0,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,3,3,0,0,0,0,0,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,4,4,4,0,4,4,0,0,0,0,0,4,4,4,4,3,3,3,3,0,3,3,3,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,4,4,4,0,0,0,0,4,
  3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,4,4,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,3,3,3,3,3,3,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,4,4,4,4,0,0,0,0,0,0,0,0,6,6,6,6,6,6,6,6,6,6,0,0,0,0,0,0,
  6,6,6,6,6,6,6,6,6,6,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,4,4,4,4,4,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,0,0,0,0,0,0,0,0,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,4,4,3,0,0,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,5,5,5,5,5,5,0,5,5,4,4,4,4,4,0,0,0,0,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,4,4,4,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,4,4,4,4,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,0,0,0,0,0,0,0,0,0,
  2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,4,2,2,4,4,2,0,0,0,0,0,0,0,0,0,4,
  4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,4,4,2,2,2,2,2,
  2,2,4,0,0,0,0,0,0,0,0,0,0,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,2,4,4,4,4,4,4,4,4,0,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,2,0,0,0,0,0,0,0,0,0,
  4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,2,
  2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,2,2,4,2,4,4,2,2,2,2,2,2,4,2,
  2,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,0,2,0,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,2,2,4,4,4,4,4,4,4,4,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  4,4,2,2,0,2,2,2,2,2,2,2,2,0,0,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,0,4,4,2,2,2,
  4,2,2,2,2,0,0,2,2,0,0,2,2,2,0,0,2,0,0,0,0,0,0,2,0,0,0,0,0,2,2,2,2,2,2,2,0,0,4,4,4,4,4,4,4,0,0,0,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,0,2,0,0,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,4,4,4,4,4,
  4,0,2,0,0,2,0,2,2,2,2,0,2,2,4,2,4,2,4,2,2,2,0,2,2,0,0,0,0,0,0,0,0,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,
  2,2,4,4,4,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,4,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,2,4,2,2,2,2,4,
  4,2,4,4,2,2,2,2,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,0,0,2,2,2,2,4,4,2,4,
  4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,2,2,4,2,4,
  4,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,4,2,2,4,4,4,4,4,4,2,4,2,2,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,2,4,2,2,4,4,4,4,2,4,4,4,4,4,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,2,4,4,2,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,
  2,2,2,2,2,2,2,0,0,2,0,0,2,2,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,0,0,4,4,2,4,2,
  2,2,2,4,2,2,2,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,0,0,4,4,2,2,2,2,4,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,4,4,4,4,4,4,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,2,2,4,4,4,4,2,
  2,2,2,2,2,2,2,4,0,0,0,0,0,0,0,0,2,4,4,4,4,4,4,2,2,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,4,4,4,2,4,4,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,2,4,4,4,2,4,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,0,4,4,4,4,4,4,2,2,
  2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,2,4,4,4,4,4,4,4,2,4,4,2,4,4,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,0,0,0,4,0,4,4,0,4,
  4,4,4,4,4,4,2,4,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,0,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,4,4,0,2,2,4,2,4,2,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,4,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,0,0,0,0,0,0,0,
  4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,0,0,0,2,2,
  4,2,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,9,9,9,9,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  4,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,4,4,4,4,4,2,2,2,4,4,4,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,
  2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,4,4,4,4,4,2,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,0,2,4,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
  2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,
  2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,0,0,2,4,4,2,1,1,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,7,7,7,7,7,7,7,7,7,7,0,0,0,0,0,0,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,2,2,2,2,2,2,2,2,2,1,1,1,1,1,1,1,1,4,4,4,4,4,
  4,4,4,2,2,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,4,4,4,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,0,0,2,0,0,2,2,0,0,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,0,2,0,2,2,2,
  2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,0,2,2,2,2,0,0,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,0,
  2,2,2,2,2,0,2,0,0,0,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,0,2,2,2,2,2,2,2,2,0,0,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,2,2,2,2,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,2,2,2,2,2,2,2,2,4,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,4,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,4,4,4,4,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  4,4,4,4,4,4,4,0,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,4,4,4,4,4,4,4,0,4,4,0,4,4,4,4,4,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,4,4,4,4,4,4,4,2,2,2,2,2,2,2,0,0,
  2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,9,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,4,4,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,4,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,4,2,2,4,2,2,2,2,2,2,2,4,4,2,2,2,2,2,4,0,0,0,0,0,0,0,0,2,2,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,0,2,2,2,2,0,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,3,0,0,3,3,3,3,3,3,3,3,3,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
  3,3,3,3,4,4,4,4,4,4,4,3,0,0,0,0,3,3,3,3,3,3,3,3,3,3,0,0,0,0,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
  5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  5,5,5,5,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,5,5,0,5,0,0,5,0,5,5,5,5,5,5,5,5,5,5,0,5,5,5,5,0,5,0,5,0,0,0,0,
  0,0,5,0,0,0,0,5,0,5,0,5,0,5,5,5,0,5,5,0,5,0,0,5,0,5,0,5,0,5,0,5,0,5,5,0,5,0,0,5,5,5,5,0,5,5,5,5,5,5,5,0,5,5,5,5,0,5,5,5,5,0,5,0,
  5,5,5,5,5,5,5,5,5,5,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,0,5,5,5,0,5,5,5,5,5,0,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  7,7,7,7,7,7,7,7,7,7,7,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
  2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,
  2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,7,7,7,7,7,7,7,7,7,7,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,
  2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,
  0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
  1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,
  4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,
};

// TODO: if kbts ever exposes this publicly, we should just use that instead
static scripz_u8 scripz__get_unicode_bidirectional_class(const scripz_u32 codepoint)
{
  return (codepoint < 1114110) ? scripz__unitcode_bidirectional_class_data[((codepoint < 1048704) ? ((kbts_un)scripz__unitcode_bidirectional_class_page_indices[codepoint / 128] * 128) : 7296) | (codepoint & 127)]  : 0;
}

#endif
#endif

#ifndef SCRIPZ_LICENSE
#define SCRIPZ_LICENSE

/*
Zlib License

Copyright (c) 2026 Hollin Wilkins

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
*/

#endif // SCRIPZ_LICENSE
