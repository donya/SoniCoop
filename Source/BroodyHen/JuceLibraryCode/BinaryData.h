/* =========================================================================================

   This is an auto-generated file: Any edits you make may be overwritten!

*/

#pragma once

namespace BinaryData
{
    extern const char*   broody_hen_solid_glow_jpg;
    const int            broody_hen_solid_glow_jpgSize = 94091;

    extern const char*   OrbitronBold_ttf;
    const int            OrbitronBold_ttfSize = 24668;

    extern const char*   knob_slider_fixed_narrow_svg;
    const int            knob_slider_fixed_narrow_svgSize = 3330;

    extern const char*   knob_scale_fixed_svg;
    const int            knob_scale_fixed_svgSize = 2951;

    // Number of elements in the namedResourceList and originalFileNames arrays.
    const int namedResourceListSize = 4;

    // Points to the start of a list of resource names.
    extern const char* namedResourceList[];

    // Points to the start of a list of resource filenames.
    extern const char* originalFilenames[];

    // If you provide the name of one of the binary resource variables above, this function will
    // return the corresponding data and its size (or a null pointer if the name isn't found).
    const char* getNamedResource (const char* resourceNameUTF8, int& dataSizeInBytes);

    // If you provide the name of one of the binary resource variables above, this function will
    // return the corresponding original, non-mangled filename (or a null pointer if the name isn't found).
    const char* getNamedResourceOriginalFilename (const char* resourceNameUTF8);
}
