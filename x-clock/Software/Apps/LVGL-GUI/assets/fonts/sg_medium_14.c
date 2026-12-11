/*******************************************************************************
 * Size: 14 px
 * Bpp: 2
 * Opts: --font assets/.cache/SpaceGrotesk-Medium.ttf --size 14 --bpp 2 --format lvgl --no-compress -r 0x20-0x7E,0x2026 -o assets/fonts/sg_medium_14.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#ifndef SG_MEDIUM_14
#define SG_MEDIUM_14 1
#endif

#if SG_MEDIUM_14

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */

    /* U+0021 "!" */
    0x38, 0x38, 0x38, 0x38, 0x38, 0x38, 0x28, 0x0,
    0x3c, 0x3c,

    /* U+0022 "\"" */
    0x3d, 0xe3, 0xdf, 0xc, 0x32, 0x8d,

    /* U+0023 "#" */
    0xe, 0x28, 0x3, 0x8a, 0x0, 0xe2, 0x81, 0xff,
    0xfd, 0xe, 0x38, 0x3, 0x8a, 0x7, 0xff, 0xf4,
    0x38, 0xe0, 0xe, 0x28, 0x3, 0x8a, 0x0,

    /* U+0024 "$" */
    0x0, 0x80, 0x1, 0xc0, 0xb, 0xf4, 0x3e, 0xed,
    0x35, 0xce, 0x39, 0xc5, 0x1f, 0xe0, 0x2, 0xfd,
    0x61, 0xcf, 0x75, 0xcb, 0x3e, 0xee, 0xb, 0xf8,
    0x1, 0xc0, 0x0, 0x80,

    /* U+0025 "%" */
    0x0, 0x0, 0x0, 0xbd, 0x2, 0x4a, 0x1c, 0x2c,
    0x2c, 0x71, 0xc0, 0x2f, 0x4d, 0x0, 0x0, 0xd0,
    0x0, 0xe, 0x0, 0x0, 0xb1, 0xf8, 0x7, 0xc,
    0x30, 0x70, 0x30, 0xc2, 0x40, 0x7e, 0x0,

    /* U+0026 "&" */
    0x1f, 0xc0, 0xe, 0x0, 0x7, 0x0, 0x1, 0xc0,
    0xb0, 0x38, 0x2c, 0x3, 0xff, 0xc3, 0x82, 0xc1,
    0xc0, 0xb0, 0x78, 0x3c, 0x7, 0xff, 0x0,

    /* U+0027 "'" */
    0x3c, 0x3c, 0xc, 0x28,

    /* U+0028 "(" */
    0x0, 0x0, 0x7d, 0x1e, 0x43, 0x80, 0x34, 0x3,
    0x0, 0x30, 0x3, 0x0, 0x30, 0x3, 0x0, 0x34,
    0x3, 0x80, 0x2d, 0x0, 0xbd, 0x0, 0x0,

    /* U+0029 ")" */
    0x0, 0x3e, 0x1, 0xe0, 0x1d, 0x3, 0x80, 0xe0,
    0x38, 0xe, 0x3, 0x80, 0xe0, 0x38, 0xd, 0x1f,
    0x3e, 0x0, 0x0,

    /* U+002A "*" */
    0x2, 0x0, 0xa9, 0xc0, 0xbc, 0x1f, 0xfe, 0xf,
    0xa0, 0x48, 0x40, 0x0, 0x0,

    /* U+002B "+" */
    0x7, 0x0, 0x1c, 0x0, 0x70, 0x2f, 0xfd, 0x7,
    0x40, 0x1c, 0x0,

    /* U+002C "," */
    0x0, 0x3c, 0x3c, 0xc, 0x38,

    /* U+002D "-" */
    0x0, 0x3f, 0xc0, 0x0,

    /* U+002E "." */
    0x0, 0x3c, 0x3c,

    /* U+002F "/" */
    0x0, 0x34, 0x1, 0xc0, 0xe, 0x0, 0x34, 0x1,
    0xc0, 0xa, 0x0, 0x34, 0x1, 0xc0, 0xb, 0x0,
    0x34, 0x1, 0xc0, 0xb, 0x0, 0x34, 0x0,

    /* U+0030 "0" */
    0xb, 0xf8, 0xb, 0x97, 0x83, 0x80, 0x70, 0xd0,
    0xd, 0x30, 0x3, 0x4c, 0x0, 0xd3, 0x40, 0x34,
    0xd0, 0x1c, 0x2d, 0x5e, 0x2, 0xfe, 0x0,

    /* U+0031 "1" */
    0xf, 0xc1, 0xec, 0x39, 0xc7, 0x1c, 0x51, 0xc0,
    0x1c, 0x1, 0xc0, 0x1c, 0x1, 0xc0, 0x1c,

    /* U+0032 "2" */
    0xb, 0xf4, 0x3d, 0x6d, 0x34, 0xe, 0x20, 0xe,
    0x0, 0x1e, 0x2, 0xf8, 0x1f, 0x80, 0x38, 0x0,
    0x75, 0x54, 0x7f, 0xfe,

    /* U+0033 "3" */
    0x3f, 0xfe, 0x15, 0x5e, 0x0, 0xb8, 0x3, 0xc0,
    0x7, 0xf8, 0x0, 0x1e, 0x60, 0xb, 0x70, 0xf,
    0x3d, 0x6d, 0xb, 0xf4,

    /* U+0034 "4" */
    0x0, 0xfc, 0x0, 0xbb, 0x0, 0x72, 0xc0, 0x38,
    0xb0, 0x1c, 0x2c, 0xe, 0xb, 0xb, 0x2, 0xc2,
    0xff, 0xfd, 0x0, 0x2c, 0x0, 0xb, 0x0,

    /* U+0035 "5" */
    0x3f, 0xfd, 0x39, 0x54, 0x34, 0x0, 0x36, 0xf4,
    0x3d, 0x2d, 0x0, 0xe, 0x20, 0xb, 0x74, 0xe,
    0x3d, 0x6d, 0xb, 0xf4,

    /* U+0036 "6" */
    0xb, 0xf4, 0x2d, 0x6d, 0x34, 0xb, 0x30, 0x1,
    0x37, 0xf8, 0x3d, 0x1e, 0x34, 0xb, 0x34, 0xb,
    0x2d, 0x6e, 0xb, 0xf4,

    /* U+0037 "7" */
    0xbf, 0xfd, 0x15, 0x5d, 0x0, 0x2c, 0x0, 0x34,
    0x0, 0xb0, 0x1, 0xd0, 0x3, 0xc0, 0x7, 0x40,
    0xf, 0x0, 0xd, 0x0,

    /* U+0038 "8" */
    0xb, 0xf8, 0xf, 0x5b, 0x87, 0x0, 0xb0, 0xe0,
    0x78, 0xf, 0xf8, 0xf, 0x57, 0x87, 0x0, 0xb1,
    0xc0, 0x2c, 0x3d, 0x6e, 0x2, 0xfe, 0x0,

    /* U+0039 "9" */
    0xb, 0xf4, 0x3d, 0x6d, 0x70, 0xf, 0x70, 0xb,
    0x38, 0x1f, 0x1f, 0xfb, 0x0, 0xb, 0x34, 0xe,
    0x3d, 0x6d, 0xb, 0xf4,

    /* U+003A ":" */
    0x3c, 0x3c, 0x0, 0x0, 0x0, 0x3c, 0x3c,

    /* U+003B ";" */
    0x3c, 0x3c, 0x0, 0x0, 0x0, 0x3c, 0x3c, 0xc,
    0x38,

    /* U+003C "<" */
    0x0, 0x20, 0x2f, 0xcb, 0xd0, 0x2d, 0x0, 0x1f,
    0xd0, 0x2, 0xd0, 0x0, 0x0,

    /* U+003D "=" */
    0xbf, 0xf4, 0x55, 0x4b, 0xff, 0x40, 0x0,

    /* U+003E ">" */
    0x50, 0x1, 0xfd, 0x0, 0x6f, 0x0, 0x6d, 0x2f,
    0x92, 0xd0, 0x0, 0x0, 0x0,

    /* U+003F "?" */
    0xb, 0xf0, 0x3d, 0x6c, 0x70, 0xd, 0x10, 0xd,
    0x0, 0xbc, 0x2, 0xd0, 0x3, 0x80, 0x0, 0x0,
    0x3, 0xc0, 0x3, 0xc0,

    /* U+0040 "@" */
    0x2, 0xff, 0x90, 0x3, 0xe5, 0x6e, 0x3, 0xc0,
    0x1, 0xd1, 0xc2, 0xf7, 0x6c, 0xe2, 0xd7, 0xd7,
    0x34, 0xe0, 0x74, 0xdd, 0x34, 0xd, 0x37, 0x4e,
    0x7, 0x4d, 0xe2, 0xd7, 0xeb, 0x1c, 0x2f, 0x7f,
    0x43, 0xc0, 0x0, 0x0, 0x3e, 0x55, 0x0, 0x1,
    0xff, 0xd0, 0x0,

    /* U+0041 "A" */
    0x3, 0xf0, 0x1, 0xdc, 0x0, 0xb3, 0x40, 0x38,
    0xa0, 0xd, 0x1c, 0x7, 0x3, 0x42, 0xff, 0xe0,
    0xe5, 0x6c, 0x70, 0x7, 0x2c, 0x0, 0xd0,

    /* U+0042 "B" */
    0x7f, 0xfd, 0x7, 0x96, 0xd0, 0xe0, 0x38, 0x38,
    0xe, 0xe, 0xb, 0x3, 0xff, 0x40, 0xe5, 0xb4,
    0x38, 0xe, 0x1e, 0x5b, 0x5f, 0xff, 0x80,

    /* U+0043 "C" */
    0x7, 0xf8, 0xb, 0x97, 0xc3, 0x80, 0x70, 0xd0,
    0x8, 0x34, 0x0, 0xd, 0x0, 0x3, 0x40, 0x34,
    0xe0, 0x1c, 0x2e, 0x5f, 0x1, 0xfe, 0x0,

    /* U+0044 "D" */
    0x7f, 0xf8, 0x7, 0x97, 0xc0, 0xe0, 0x34, 0x38,
    0xe, 0xe, 0x3, 0x83, 0x80, 0xe0, 0xe0, 0x38,
    0x38, 0xd, 0x1e, 0x5f, 0x1f, 0xfe, 0x0,

    /* U+0045 "E" */
    0xff, 0xf3, 0x95, 0x4e, 0x0, 0x38, 0x0, 0xe0,
    0x3, 0xff, 0xce, 0x54, 0x38, 0x0, 0xe5, 0x53,
    0xff, 0xd0,

    /* U+0046 "F" */
    0xff, 0xf3, 0x95, 0x4e, 0x0, 0x38, 0x0, 0xe0,
    0x3, 0xff, 0x8e, 0x54, 0x38, 0x0, 0xe0, 0x3,
    0x80, 0x0,

    /* U+0047 "G" */
    0x7, 0xf8, 0xb, 0x97, 0xc3, 0x80, 0x70, 0xd0,
    0x4, 0x34, 0x0, 0xd, 0x3f, 0xd3, 0x40, 0x74,
    0xe0, 0x1d, 0x2e, 0x5f, 0x42, 0xfd, 0xd0,

    /* U+0048 "H" */
    0xe0, 0x1c, 0xe0, 0x1c, 0xe0, 0x1c, 0xe0, 0x1c,
    0xe0, 0x1c, 0xff, 0xfc, 0xe5, 0x6c, 0xe0, 0x1c,
    0xe0, 0x1c, 0xe0, 0x1c,

    /* U+0049 "I" */
    0xee, 0xee, 0xee, 0xee, 0xee,

    /* U+004A "J" */
    0x1, 0xff, 0x0, 0x7d, 0x0, 0x38, 0x0, 0x38,
    0x0, 0x38, 0x0, 0x38, 0x70, 0x38, 0x70, 0x38,
    0x3d, 0xb4, 0x1f, 0xe0,

    /* U+004B "K" */
    0xe0, 0x3c, 0xe0, 0xf0, 0xe2, 0xd0, 0xe7, 0x40,
    0xfe, 0x0, 0xfd, 0x0, 0xeb, 0x40, 0xe3, 0xc0,
    0xe0, 0xf0, 0xe0, 0x3c,

    /* U+004C "L" */
    0xe0, 0x3, 0x80, 0xe, 0x0, 0x38, 0x0, 0xe0,
    0x3, 0x80, 0xe, 0x0, 0x38, 0x0, 0xe5, 0x53,
    0xff, 0xd0,

    /* U+004D "M" */
    0xfc, 0x2, 0xf3, 0xb0, 0xe, 0xcd, 0xd0, 0x37,
    0x36, 0x81, 0xdc, 0xd7, 0xa, 0x73, 0x4c, 0x35,
    0xcd, 0x34, 0xc7, 0x34, 0xe7, 0x1c, 0xd2, 0xe8,
    0x73, 0x47, 0xe1, 0xc0,

    /* U+004E "N" */
    0xfc, 0xd, 0xed, 0xd, 0xee, 0xd, 0xeb, 0xd,
    0xe3, 0x4d, 0xe3, 0x8d, 0xe2, 0xcd, 0xe1, 0xdd,
    0xe0, 0xed, 0xe0, 0xbd,

    /* U+004F "O" */
    0x7, 0xf8, 0xb, 0x97, 0xc3, 0x80, 0x34, 0xd0,
    0xe, 0x34, 0x3, 0x8d, 0x0, 0xe3, 0x40, 0x38,
    0xe0, 0xd, 0x2e, 0x5f, 0x1, 0xfe, 0x0,

    /* U+0050 "P" */
    0xff, 0xe0, 0xe5, 0xb8, 0xe0, 0x2c, 0xe0, 0x2c,
    0xe0, 0x3c, 0xff, 0xf0, 0xe5, 0x0, 0xe0, 0x0,
    0xe0, 0x0, 0xe0, 0x0,

    /* U+0051 "Q" */
    0x7, 0xf8, 0xb, 0x97, 0xc3, 0x80, 0x34, 0xd0,
    0xe, 0x34, 0x3, 0x8d, 0x0, 0xe3, 0x40, 0x38,
    0xe0, 0xd, 0x2e, 0x5f, 0x1, 0xfe, 0x0, 0xd,
    0x0, 0x3, 0xe0, 0x0, 0x0, 0x0,

    /* U+0052 "R" */
    0xff, 0xe0, 0xe5, 0x7c, 0xe0, 0x1c, 0xe0, 0x1c,
    0xe0, 0x38, 0xff, 0xf0, 0xe5, 0x7c, 0xe0, 0x2c,
    0xe0, 0x2c, 0xe0, 0x2c,

    /* U+0053 "S" */
    0xb, 0xf4, 0x3d, 0x6d, 0x34, 0xe, 0x38, 0x5,
    0x1f, 0xd0, 0x1, 0xbd, 0x60, 0xf, 0x74, 0xb,
    0x3d, 0x6e, 0xb, 0xf8,

    /* U+0054 "T" */
    0xbf, 0xff, 0x17, 0xd5, 0x2, 0xc0, 0x2, 0xc0,
    0x2, 0xc0, 0x2, 0xc0, 0x2, 0xc0, 0x2, 0xc0,
    0x2, 0xc0, 0x2, 0xc0,

    /* U+0055 "U" */
    0x34, 0x3, 0x4d, 0x0, 0xd3, 0x40, 0x34, 0xd0,
    0xd, 0x34, 0x3, 0x4d, 0x0, 0xd3, 0x40, 0x34,
    0xe0, 0x1d, 0x1e, 0x5f, 0x1, 0xfe, 0x0,

    /* U+0056 "V" */
    0xb0, 0x7, 0x1d, 0x2, 0xc3, 0x80, 0xe0, 0xb0,
    0x34, 0x1c, 0x1c, 0x3, 0x4b, 0x0, 0xe3, 0x80,
    0x2c, 0xd0, 0x7, 0xb0, 0x0, 0xfc, 0x0,

    /* U+0057 "W" */
    0x70, 0x3e, 0xb, 0x70, 0x7b, 0xe, 0x34, 0xb7,
    0xe, 0x34, 0xa3, 0xd, 0x38, 0xd3, 0x4d, 0x28,
    0xd3, 0x5c, 0x2c, 0xc2, 0x9c, 0x1d, 0xc2, 0xec,
    0x1e, 0xc1, 0xe8, 0xf, 0x80, 0xf8,

    /* U+0058 "X" */
    0x74, 0x7, 0x4b, 0x3, 0x80, 0xe2, 0xc0, 0x2d,
    0xe0, 0x3, 0xf0, 0x0, 0xfc, 0x0, 0x77, 0x40,
    0x38, 0xb0, 0x2c, 0xe, 0x1d, 0x1, 0xd0,

    /* U+0059 "Y" */
    0xb0, 0x7, 0xe, 0x3, 0x82, 0xc1, 0xc0, 0x38,
    0xe0, 0x7, 0xb0, 0x0, 0xf8, 0x0, 0x2c, 0x0,
    0x7, 0x0, 0x1, 0xc0, 0x0, 0x70, 0x0,

    /* U+005A "Z" */
    0x3f, 0xfd, 0x15, 0x6d, 0x0, 0x3c, 0x0, 0xb0,
    0x2, 0xd0, 0x7, 0x80, 0xf, 0x0, 0x3c, 0x0,
    0x79, 0x54, 0x7f, 0xfd,

    /* U+005B "[" */
    0x0, 0xbe, 0xe0, 0xd0, 0xd0, 0xd0, 0xd0, 0xd0,
    0xd0, 0xd0, 0xd0, 0xd0, 0xe0, 0xfe, 0x0,

    /* U+005C "\\" */
    0x34, 0x0, 0xb0, 0x1, 0xc0, 0x3, 0x40, 0xa,
    0x0, 0x1c, 0x0, 0x34, 0x0, 0xe0, 0x1, 0xc0,
    0x3, 0x40, 0xe, 0x0, 0x2c, 0x0, 0x34,

    /* U+005D "]" */
    0x0, 0xfe, 0xb, 0xb, 0xb, 0xb, 0xb, 0xb,
    0xb, 0xb, 0xb, 0xb, 0xb, 0xfe, 0x0,

    /* U+005E "^" */
    0xf, 0x80, 0xb7, 0x43, 0x4b, 0x2c, 0xd,

    /* U+005F "_" */
    0x0, 0x3, 0xff, 0xe0, 0x0, 0x0,

    /* U+0060 "`" */
    0x38, 0x1c,

    /* U+0061 "a" */
    0xb, 0xe0, 0x3c, 0x78, 0x10, 0x2c, 0x2f, 0xfc,
    0x74, 0x3c, 0x79, 0xbd, 0x2f, 0x9e,

    /* U+0062 "b" */
    0xe0, 0x0, 0xe0, 0x0, 0xe0, 0x0, 0xeb, 0xe0,
    0xf9, 0x78, 0xe0, 0x1c, 0xe0, 0xc, 0xe0, 0x1c,
    0xf9, 0x78, 0xeb, 0xe0,

    /* U+0063 "c" */
    0xb, 0xf4, 0x2d, 0x6c, 0x34, 0x9, 0x70, 0x0,
    0x34, 0x9, 0x2d, 0x6c, 0xb, 0xf4,

    /* U+0064 "d" */
    0x0, 0xb, 0x0, 0xb, 0x0, 0xb, 0xb, 0xeb,
    0x3d, 0x6f, 0x34, 0xb, 0x70, 0xb, 0x34, 0xb,
    0x3d, 0x6f, 0xb, 0xeb,

    /* U+0065 "e" */
    0xb, 0xe0, 0x2d, 0x7c, 0x34, 0xd, 0x7f, 0xfd,
    0x34, 0x0, 0x2d, 0x6c, 0xb, 0xf4,

    /* U+0066 "f" */
    0x7, 0xd0, 0xb0, 0xb, 0xb, 0xfe, 0xf, 0x0,
    0xb0, 0xb, 0x0, 0xb0, 0xb, 0x0, 0xb0,

    /* U+0067 "g" */
    0xb, 0xeb, 0x3d, 0x6f, 0x34, 0xb, 0x70, 0xb,
    0x34, 0xb, 0x3d, 0x6f, 0xb, 0xeb, 0x0, 0xb,
    0x5, 0x5b, 0xf, 0xfe,

    /* U+0068 "h" */
    0xe0, 0x3, 0x80, 0xe, 0x0, 0x3a, 0xf4, 0xf4,
    0xb7, 0x80, 0xee, 0x3, 0xb8, 0xe, 0xe0, 0x3b,
    0x80, 0xe0,

    /* U+0069 "i" */
    0x38, 0xe0, 0xe, 0x38, 0xe3, 0x8e, 0x38, 0xe0,

    /* U+006A "j" */
    0xe, 0xe, 0x0, 0xe, 0xe, 0xe, 0xe, 0xe,
    0xe, 0xe, 0xe, 0xe, 0x7c,

    /* U+006B "k" */
    0xe0, 0x3, 0x80, 0xe, 0x0, 0x38, 0x3c, 0xe3,
    0xc3, 0xbc, 0xf, 0xc0, 0x3b, 0xc0, 0xe3, 0xc3,
    0x83, 0xc0,

    /* U+006C "l" */
    0xee, 0xee, 0xee, 0xee, 0xee,

    /* U+006D "m" */
    0xef, 0xcb, 0xcf, 0xf, 0x4f, 0xe0, 0xb0, 0x7e,
    0xb, 0x7, 0xe0, 0xb0, 0x7e, 0xb, 0x7, 0xe0,
    0xb0, 0x70,

    /* U+006E "n" */
    0xeb, 0xd3, 0xd1, 0xde, 0x3, 0xb8, 0xe, 0xe0,
    0x3b, 0x80, 0xee, 0x3, 0x80,

    /* U+006F "o" */
    0xb, 0xf4, 0x2d, 0x6d, 0x34, 0xf, 0x70, 0xb,
    0x34, 0xf, 0x2d, 0x6d, 0xb, 0xf4,

    /* U+0070 "p" */
    0xeb, 0xe0, 0xf4, 0x38, 0xe0, 0x1c, 0xe0, 0xc,
    0xe0, 0x1c, 0xf9, 0x78, 0xeb, 0xe0, 0xe0, 0x0,
    0xe0, 0x0, 0xe0, 0x0,

    /* U+0071 "q" */
    0xb, 0xeb, 0x3d, 0x6f, 0x34, 0xb, 0x70, 0xb,
    0x34, 0xb, 0x3d, 0x6f, 0xb, 0xeb, 0x0, 0xb,
    0x0, 0xb, 0x0, 0xb,

    /* U+0072 "r" */
    0xef, 0xf5, 0xe0, 0xe0, 0xe0, 0xe0, 0xe0,

    /* U+0073 "s" */
    0x1f, 0xd0, 0xe1, 0xd3, 0x80, 0x2, 0xf8, 0x10,
    0x38, 0xe0, 0xe1, 0xfe, 0x0,

    /* U+0074 "t" */
    0xa, 0x0, 0xa0, 0xbf, 0xf0, 0xf0, 0xa, 0x0,
    0xa0, 0xa, 0x0, 0xb0, 0x7, 0xe0,

    /* U+0075 "u" */
    0xd0, 0x3b, 0x40, 0xed, 0x3, 0xb4, 0xe, 0xd0,
    0x3a, 0xd6, 0xe2, 0xf7, 0x80,

    /* U+0076 "v" */
    0x70, 0x1c, 0x34, 0x2c, 0x38, 0x34, 0x2c, 0x70,
    0xd, 0xb0, 0xe, 0xd0, 0xb, 0xc0,

    /* U+0077 "w" */
    0x70, 0xbc, 0x34, 0xd3, 0xb0, 0xc3, 0x4c, 0xc7,
    0xe, 0x73, 0x5c, 0x2a, 0x8a, 0xa0, 0x7a, 0x1f,
    0x81, 0xf4, 0x7d, 0x0,

    /* U+0078 "x" */
    0x38, 0xd, 0x1c, 0x3c, 0xe, 0x70, 0x3, 0xd0,
    0x7, 0xe0, 0x1d, 0x38, 0x38, 0x1d,

    /* U+0079 "y" */
    0xd0, 0x3b, 0x40, 0xed, 0x3, 0xb4, 0xe, 0xd0,
    0x3a, 0xd6, 0xe2, 0xf7, 0x80, 0xe, 0x15, 0x78,
    0xff, 0xc0,

    /* U+007A "z" */
    0x3f, 0xf4, 0x2, 0xd0, 0x1e, 0x1, 0xe0, 0x1e,
    0x0, 0xe0, 0x3, 0xff, 0x80,

    /* U+007B "{" */
    0x0, 0x0, 0x1f, 0xc0, 0xb0, 0x2, 0xc0, 0xb,
    0x0, 0x2c, 0x0, 0xb0, 0x1f, 0x40, 0x1b, 0x0,
    0x2c, 0x0, 0xb0, 0x2, 0xc0, 0xb, 0x0, 0x1f,
    0xc0, 0x0, 0x0,

    /* U+007C "|" */
    0x4d, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xd0,

    /* U+007D "}" */
    0x0, 0xf, 0xe0, 0xb, 0x0, 0xb0, 0xb, 0x0,
    0xb0, 0xb, 0x0, 0x3f, 0xb, 0x40, 0xb0, 0xb,
    0x0, 0xb0, 0xb, 0xf, 0xe0, 0x0, 0x0,

    /* U+007E "~" */
    0x2, 0x0, 0x1f, 0xed, 0x34, 0xf4, 0x0, 0x0,

    /* U+2026 "…" */
    0x0, 0x0, 0x3, 0xcf, 0x2d, 0x3c, 0xb1, 0xd0
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 57, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 0, .adv_w = 62, .box_w = 4, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 10, .adv_w = 105, .box_w = 6, .box_h = 4, .ofs_x = 0, .ofs_y = 6},
    {.bitmap_index = 16, .adv_w = 142, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 39, .adv_w = 136, .box_w = 8, .box_h = 14, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 67, .adv_w = 171, .box_w = 11, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 98, .adv_w = 134, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 121, .adv_w = 61, .box_w = 4, .box_h = 4, .ofs_x = 0, .ofs_y = 6},
    {.bitmap_index = 125, .adv_w = 87, .box_w = 6, .box_h = 15, .ofs_x = 0, .ofs_y = -4},
    {.bitmap_index = 148, .adv_w = 86, .box_w = 5, .box_h = 15, .ofs_x = 0, .ofs_y = -4},
    {.bitmap_index = 167, .adv_w = 119, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 180, .adv_w = 139, .box_w = 7, .box_h = 6, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 191, .adv_w = 61, .box_w = 4, .box_h = 5, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 196, .adv_w = 99, .box_w = 5, .box_h = 3, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 200, .adv_w = 62, .box_w = 4, .box_h = 3, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 203, .adv_w = 85, .box_w = 7, .box_h = 13, .ofs_x = -1, .ofs_y = -3},
    {.bitmap_index = 226, .adv_w = 144, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 249, .adv_w = 97, .box_w = 6, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 264, .adv_w = 134, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 284, .adv_w = 136, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 304, .adv_w = 141, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 327, .adv_w = 134, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 347, .adv_w = 138, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 367, .adv_w = 125, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 387, .adv_w = 137, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 410, .adv_w = 138, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 430, .adv_w = 62, .box_w = 4, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 437, .adv_w = 62, .box_w = 4, .box_h = 9, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 446, .adv_w = 139, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 459, .adv_w = 139, .box_w = 7, .box_h = 4, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 466, .adv_w = 139, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 479, .adv_w = 130, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 499, .adv_w = 228, .box_w = 13, .box_h = 13, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 542, .adv_w = 142, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 565, .adv_w = 149, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 588, .adv_w = 144, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 611, .adv_w = 149, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 634, .adv_w = 125, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 652, .adv_w = 120, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 670, .adv_w = 148, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 693, .adv_w = 147, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 713, .adv_w = 57, .box_w = 2, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 718, .adv_w = 135, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 738, .adv_w = 138, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 758, .adv_w = 122, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 776, .adv_w = 196, .box_w = 11, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 804, .adv_w = 149, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 824, .adv_w = 151, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 847, .adv_w = 135, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 867, .adv_w = 151, .box_w = 9, .box_h = 13, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 897, .adv_w = 142, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 917, .adv_w = 136, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 937, .adv_w = 132, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 957, .adv_w = 150, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 980, .adv_w = 139, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1003, .adv_w = 199, .box_w = 12, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1033, .adv_w = 144, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1056, .adv_w = 138, .box_w = 9, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1079, .adv_w = 129, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1099, .adv_w = 78, .box_w = 4, .box_h = 15, .ofs_x = 1, .ofs_y = -4},
    {.bitmap_index = 1114, .adv_w = 85, .box_w = 7, .box_h = 13, .ofs_x = -1, .ofs_y = -3},
    {.bitmap_index = 1137, .adv_w = 78, .box_w = 4, .box_h = 15, .ofs_x = 0, .ofs_y = -4},
    {.bitmap_index = 1152, .adv_w = 139, .box_w = 7, .box_h = 4, .ofs_x = 1, .ofs_y = 6},
    {.bitmap_index = 1159, .adv_w = 139, .box_w = 7, .box_h = 3, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1165, .adv_w = 65, .box_w = 4, .box_h = 2, .ofs_x = 0, .ofs_y = 8},
    {.bitmap_index = 1167, .adv_w = 129, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1181, .adv_w = 144, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1201, .adv_w = 133, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1215, .adv_w = 144, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1235, .adv_w = 131, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1249, .adv_w = 98, .box_w = 6, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1264, .adv_w = 143, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1284, .adv_w = 138, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1302, .adv_w = 57, .box_w = 3, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1310, .adv_w = 58, .box_w = 4, .box_h = 13, .ofs_x = -1, .ofs_y = -3},
    {.bitmap_index = 1323, .adv_w = 123, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1341, .adv_w = 57, .box_w = 2, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1346, .adv_w = 192, .box_w = 10, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1364, .adv_w = 138, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1377, .adv_w = 138, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1391, .adv_w = 144, .box_w = 8, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1411, .adv_w = 144, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1431, .adv_w = 87, .box_w = 4, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1438, .adv_w = 118, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1451, .adv_w = 103, .box_w = 6, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1465, .adv_w = 138, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1478, .adv_w = 122, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1492, .adv_w = 177, .box_w = 11, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1512, .adv_w = 133, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1526, .adv_w = 138, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1544, .adv_w = 116, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1557, .adv_w = 101, .box_w = 7, .box_h = 15, .ofs_x = 0, .ofs_y = -4},
    {.bitmap_index = 1584, .adv_w = 56, .box_w = 2, .box_h = 15, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1592, .adv_w = 101, .box_w = 6, .box_h = 15, .ofs_x = 0, .ofs_y = -4},
    {.bitmap_index = 1615, .adv_w = 139, .box_w = 8, .box_h = 4, .ofs_x = 0, .ofs_y = 3},
    {.bitmap_index = 1623, .adv_w = 166, .box_w = 10, .box_h = 3, .ofs_x = 0, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/



/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 32, .range_length = 95, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 8230, .range_length = 1, .glyph_id_start = 96,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Map glyph_ids to kern left classes*/
static const uint8_t kern_left_class_mapping[] =
{
    0, 1, 0, 2, 0, 0, 0, 0,
    2, 3, 0, 0, 0, 4, 5, 6,
    7, 8, 0, 9, 10, 11, 12, 13,
    14, 15, 16, 0, 0, 0, 0, 0,
    0, 0, 17, 18, 19, 20, 21, 22,
    23, 0, 0, 24, 25, 26, 0, 0,
    20, 27, 20, 28, 29, 30, 31, 32,
    33, 34, 35, 36, 37, 38, 0, 0,
    0, 0, 39, 40, 40, 0, 40, 41,
    0, 42, 43, 43, 44, 0, 42, 42,
    40, 40, 0, 45, 46, 47, 0, 48,
    49, 50, 0, 51, 37, 0, 52, 0,
    6
};

/*Map glyph_ids to kern right classes*/
static const uint8_t kern_right_class_mapping[] =
{
    0, 1, 0, 2, 0, 0, 0, 0,
    2, 0, 3, 0, 0, 4, 5, 4,
    6, 7, 8, 9, 10, 11, 0, 12,
    13, 14, 15, 0, 0, 0, 0, 0,
    16, 0, 17, 18, 19, 18, 0, 0,
    19, 0, 0, 20, 0, 0, 0, 0,
    19, 0, 19, 0, 21, 22, 23, 24,
    25, 26, 27, 28, 0, 29, 30, 0,
    0, 0, 31, 0, 32, 32, 32, 33,
    32, 0, 34, 35, 0, 36, 37, 37,
    32, 37, 32, 37, 38, 39, 40, 41,
    42, 43, 40, 44, 45, 0, 30, 0,
    4
};

/*Kern values between classes*/
static const int8_t kern_class_values[] =
{
    0, 0, 0, -7, -6, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -3, 0, 0, 0, 0, -6, 0, -3,
    -2, 0, -2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -6, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -9,
    0, 0, 0, 0, 0, -17, 0, -1,
    -19, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -5, -6, 2, 0, 0,
    0, 0, -2, 2, 0, 0, 0, 0,
    0, 0, 0, 0, 4, 0, 0, 0,
    -2, -7, -1, 0, -8, -2, 0, -2,
    -2, 0, -2, 0, -2, -8, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -2, -4, -2, 0, 9, 0, 0, -2,
    -2, -2, -4, -2, 0, 0, 0, -7,
    0, 0, 0, 0, 0, -3, -10, 0,
    0, 0, -2, -8, 0, 0, 0, 0,
    0, -4, 0, 0, -22, -3, -16, -9,
    0, -24, 0, 0, 0, 0, -2, -13,
    0, 3, 0, 0, 0, -13, 0, -9,
    -6, 0, 0, 0, -6, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -11, 0, 0, 0, -2, 0, 0, 0,
    0, -18, 0, -10, -3, -9, -21, -5,
    0, 0, 0, 0, -5, 0, 0, 0,
    0, 0, -5, 0, -3, -2, -8, -5,
    0, -7, 0, 0, 0, 0, 0, -3,
    -10, 0, 0, 0, -2, -8, 0, 0,
    0, 0, 0, -4, 0, 0, -22, -3,
    -16, -9, 0, -24, 0, 0, 0, 0,
    -2, -13, 0, 0, 0, 0, 0, -13,
    0, -9, -6, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -1, 0,
    0, -6, 0, 3, 0, 3, 0, 0,
    0, 0, 0, 0, -3, -4, 0, 5,
    5, 0, 0, -2, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -2, -3, 0,
    0, 0, 0, 0, 0, 0, 0, -4,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -2, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -5, 0, -2, 0, -1, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -4, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -9, 0, 0, 0, 0,
    0, -7, 0, 0, 0, 0, -8, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -4, -2,
    0, 0, 0, -3, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -2, 0,
    0, 0, 0, -1, -1, 0, 0, 0,
    -3, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -2, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -15, -11, 0, -1,
    -2, -2, 0, -12, -1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -2, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -2, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -2, -2, 0,
    0, 0, 0, 0, 0, 0, 0, -4,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -2, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -3, -17, -2, 0, -2, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -6,
    0, 0, -2, 0, 0, -16, -3, -11,
    -5, 0, -17, 0, -1, 0, 0, 0,
    -5, 0, 0, 0, 0, 0, -5, 0,
    -3, -1, 0, 0, 0, 0, 0, -1,
    0, 0, -1, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -1, 0, 0,
    0, 0, -3, 0, -3, 0, -3, -3,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -2, 0, 0, 0, 0, -3,
    0, -2, 0, -2, -4, -1, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -1, -2, -4, 0, -5, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -2,
    -5, 0, 0, 0, -6, 0, -3, -2,
    -5, -6, -3, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -17, -1, -9, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -10, 0, -2, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -2,
    -1, 0, 0, 0, 0, 0, -2, 0,
    0, 0, 0, 0, 0, 0, 0, -3,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -6, 0, -4, -1, 0,
    -7, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -13, -11,
    -11, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -8, 0, -4, -7, 0,
    0, 0, 0, 0, 0, 0, 0, 2,
    0, -7, -7, 0, 0, 0, 0, -7,
    0, 0, -7, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -9, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -7, 0, -1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -4,
    -6, 0, 0, 0, 0, -2, -6, -2,
    -6, -4, 0, 0, 0, -6, -24, -2,
    0, -9, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -5,
    0, 0, -21, -4, -17, -6, 0, -26,
    0, -10, 0, 0, 0, -10, 0, 0,
    0, 0, 0, -10, 0, -7, -2, 0,
    0, 0, 0, 0, -2, -23, -7, -17,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -12, -1, 0, -11, 0, 0,
    0, -1, 0, -5, -2, -4, 0, 0,
    -2, -3, 0, 0, 0, 0, 0, -3,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -1, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, -2, 0, -3, 0,
    0, -4, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -2, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -1, 0, 0,
    0, -6, 0, -2, 0, -2, -5, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -6, 0, 0, -22, -18, -18, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -16, 0, -6, -19, -3, 0, 0,
    0, 0, 0, 0, 0, 3, 0, -19,
    -22, -12, -2, -2, 0, -16, -18, -12,
    -17, -15, -16, -18, -17, 0, 0, 0,
    0, -3, 0, -4, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -3, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -3, 0, 0, -16, -10,
    -14, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -11, 0, -3, 0, -2,
    0, 0, 0, 0, 0, 0, 0, 3,
    0, -7, -7, -2, 0, 0, 0, -2,
    -7, -2, -2, -3, -3, -6, -2, 0,
    -2, 0, 0, -9, -3, -8, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -5, 0, -2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -2, -2,
    -1, 0, 0, 0, 0, 0, -1, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -9, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -5,
    -2, -2, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -1, -4, -4, 0, 0,
    0, 0, -2, -4, -2, -4, -2, 0,
    0, 0, -2, 0, 0, -24, -21, -18,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -17, 0, -6, -21, -4, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -19, -19, -10, 0, 0, 0, -16, -18,
    -10, -17, -14, -15, -16, -16, 0, 0,
    0, 0, 0, -10, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -3, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -2, -4,
    0, 0, 0, 0, 0, -4, -1, -2,
    -1, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -2, -6, 0, 0, -6, -2,
    0, -2, -2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -2, 0, 0, 8, 0,
    0, 0, 0, 0, -1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -5, -2, -2, -18, -4,
    -14, -8, 0, -18, 0, 0, 0, -2,
    -4, -13, 0, 15, 0, 0, -2, -13,
    -5, -5, -2, 0, 0, 0, 0, -6,
    -3, 0, -2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -4, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -5, 0, 0, -3, -8, 0,
    0, 0, 0, -1, -8, -3, -6, -1,
    0, 0, 0, 0, -6, -4, -2, 0,
    -4, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -4,
    -2, 0, 0, -4, 0, 0, 0, 0,
    0, -4, 0, -4, -1, -7, -3, 0,
    0, 3, 0, -14, -3, -7, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 4, 0, -2, -4,
    -26, -6, -6, -6, 0, -1, -3, 0,
    0, 0, 0, 0, 0, 0, -5, -2,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -5, 0, 0, 0, -3, 0, 0,
    0, 0, 0, -3, -2, -3, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 5, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -7, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -2, -6, 0,
    0, 0, 0, 0, -3, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -16,
    -4, -8, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -3, -4, 0, 0, 0, 0,
    0, -2, 0, 0, 0, 0, 0, 0,
    0, 0, -2, -2, 0, 0, -2, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -2, 0, -1,
    0, -2, 0, 0, 0, 0, 0, -2,
    0, -4, -1, -2, 0, 0, 0, 2,
    0, 0, -4, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, -4, -6, 0,
    0, 0, 0, 0, -30, 0, 0, 0,
    0, 0, 0, 0, 0, -4, -9, -3,
    -5, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    -1, -3, -4, 0, 0, 0, 0, 0,
    -3, 0, 0, 0, 0, 0, 0, 0,
    0, 0, -2, -6, -2, -2, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -1, -1,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -8, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, -2, -7, 0, 0, 0,
    0, 0, -2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, -5, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, -3, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, -6,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0
};


/*Collect the kern class' data in one place*/
static const lv_font_fmt_txt_kern_classes_t kern_classes =
{
    .class_pair_values   = kern_class_values,
    .left_class_mapping  = kern_left_class_mapping,
    .right_class_mapping = kern_right_class_mapping,
    .left_class_cnt      = 52,
    .right_class_cnt     = 45,
};

/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = &kern_classes,
    .kern_scale = 16,
    .cmap_num = 2,
    .bpp = 2,
    .kern_classes = 1,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t sg_medium_14 = {
#else
lv_font_t sg_medium_14 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 16,          /*The maximum line height required by the font*/
    .base_line = 4,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if SG_MEDIUM_14*/

