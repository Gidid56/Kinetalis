#pragma once
#include <cstdint>
#include "math/vector.h"

namespace utility
{
    // RGB color represented by a 3-byte array
    // Each color component has a range [0, 255]
    // Some basic colors are predefined
    //
    // Color data originate from resources/codegen/colors.xlsx.
    //
    using Color = math::Vector<3, std::uint8_t>;

    namespace color
    {
        constexpr Color mediumVioletRed{ 199, 21, 133 };
        constexpr Color deepPink{ 255, 20, 147 };
        constexpr Color paleVioletRed{ 219, 112, 147 };
        constexpr Color hotPink{ 255, 105, 180 };
        constexpr Color lightPink{ 255, 182, 193 };
        constexpr Color pink{ 255, 192, 203 };

        constexpr Color darkRed{ 139, 0, 0 };
        constexpr Color red{ 255, 0, 0 };
        constexpr Color firebrick{ 178, 34, 34 };
        constexpr Color crimson{ 220, 20, 60 };
        constexpr Color indianRed{ 205, 92, 92 };
        constexpr Color lightCoral{ 240, 128, 128 };
        constexpr Color salmon{ 250, 128, 114 };
        constexpr Color darkSalmon{ 233, 150, 122 };
        constexpr Color lightSalmon{ 255, 160, 122 };

        constexpr Color orangeRed{ 255, 69, 0 };
        constexpr Color tomato{ 255, 99, 71 };
        constexpr Color darkOrange{ 255, 140, 0 };
        constexpr Color coral{ 255, 127, 80 };
        constexpr Color orange{ 255, 165, 0 };

        constexpr Color darkKhaki{ 189, 183, 107 };
        constexpr Color gold{ 255, 215, 0 };
        constexpr Color khaki{ 240, 230, 140 };
        constexpr Color peachPuff{ 255, 218, 185 };
        constexpr Color yellow{ 255, 255, 0 };
        constexpr Color paleGoldenrod{ 238, 232, 170 };
        constexpr Color moccasin{ 255, 228, 181 };
        constexpr Color papayaWhip{ 255, 239, 213 };
        constexpr Color lightGoldenrodYellow{ 250, 250, 210 };
        constexpr Color lemonChiffon{ 255, 250, 205 };
        constexpr Color lightYellow{ 255, 255, 224 };

        constexpr Color maroon{ 128, 0, 0 };
        constexpr Color brown{ 165, 42, 42 };
        constexpr Color saddleBrown{ 139, 69, 19 };
        constexpr Color sienna{ 160, 82, 45 };
        constexpr Color chocolate{ 210, 105, 30 };
        constexpr Color darkGoldenrod{ 184, 134, 11 };
        constexpr Color peru{ 205, 133, 63 };
        constexpr Color rosyBrown{ 188, 143, 143 };
        constexpr Color goldenrod{ 218, 165, 32 };
        constexpr Color sandyBrown{ 244, 164, 96 };
        constexpr Color tan{ 210, 180, 140 };
        constexpr Color burlywood{ 222, 184, 135 };
        constexpr Color wheat{ 245, 222, 179 };
        constexpr Color navajoWhite{ 255, 222, 173 };
        constexpr Color bisque{ 255, 228, 196 };
        constexpr Color blanchedAlmond{ 255, 235, 205 };
        constexpr Color cornsilk{ 255, 248, 220 };

        constexpr Color indigo{ 75, 0, 130 };
        constexpr Color purple{ 128, 0, 128 };
        constexpr Color darkMagenta{ 139, 0, 139 };
        constexpr Color darkViolet{ 148, 0, 211 };
        constexpr Color darkSlateBlue{ 72, 61, 139 };
        constexpr Color blueViolet{ 138, 43, 226 };
        constexpr Color darkOrchid{ 153, 50, 204 };
        constexpr Color fuchsia{ 255, 0, 255 };
        constexpr Color magenta{ fuchsia };
        constexpr Color slateBlue{ 106, 90, 205 };
        constexpr Color mediumSlateBlue{ 123, 104, 238 };
        constexpr Color mediumOrchid{ 186, 85, 211 };
        constexpr Color mediumPurple{ 147, 112, 219 };
        constexpr Color orchid{ 218, 112, 214 };
        constexpr Color violet{ 238, 130, 238 };
        constexpr Color plum{ 221, 160, 221 };
        constexpr Color thistle{ 216, 191, 216 };
        constexpr Color lavender{ 230, 230, 250 };

        constexpr Color midnightBlue{ 25, 25, 112 };
        constexpr Color navy{ 0, 0, 128 };
        constexpr Color darkBlue{ 0, 0, 139 };
        constexpr Color mediumBlue{ 0, 0, 205 };
        constexpr Color blue{ 0, 0, 255 };
        constexpr Color royalBlue{ 65, 105, 225 };
        constexpr Color steelBlue{ 70, 130, 180 };
        constexpr Color dodgerBlue{ 30, 144, 255 };
        constexpr Color deepSkyBlue{ 0, 191, 255 };
        constexpr Color cornflowerBlue{ 100, 149, 237 };
        constexpr Color skyBlue{ 135, 206, 235 };
        constexpr Color lightSkyBlue{ 135, 206, 250 };
        constexpr Color lightSteelBlue{ 176, 196, 222 };
        constexpr Color lightBlue{ 173, 216, 230 };
        constexpr Color powderBlue{ 176, 224, 230 };

        constexpr Color teal{ 0, 128, 128 };
        constexpr Color darkCyan{ 0, 139, 139 };
        constexpr Color lightSeaGreen{ 32, 178, 170 };
        constexpr Color cadetBlue{ 95, 158, 160 };
        constexpr Color darkTurquoise{ 0, 206, 209 };
        constexpr Color mediumTurquoise{ 72, 209, 204 };
        constexpr Color turquoise{ 64, 224, 208 };
        constexpr Color aqua{ 0, 255, 255 };
        constexpr Color cyan{ aqua };
        constexpr Color aquamarine{ 127, 255, 212 };
        constexpr Color paleTurquoise{ 175, 238, 238 };
        constexpr Color lightCyan{ 224, 255, 255 };

        constexpr Color darkGreen{ 0, 100, 0 };
        constexpr Color green{ 0, 128, 0 };
        constexpr Color darkOliveGreen{ 85, 107, 47 };
        constexpr Color forestGreen{ 34, 139, 34 };
        constexpr Color seaGreen{ 46, 139, 87 };
        constexpr Color olive{ 128, 128, 0 };
        constexpr Color oliveDrab{ 107, 142, 35 };
        constexpr Color mediumSeaGreen{ 60, 179, 113 };
        constexpr Color limeGreen{ 50, 205, 50 };
        constexpr Color lime{ 0, 255, 0 };
        constexpr Color springGreen{ 0, 255, 127 };
        constexpr Color mediumSpringGreen{ 0, 250, 154 };
        constexpr Color darkSeaGreen{ 143, 188, 143 };
        constexpr Color mediumAquamarine{ 102, 205, 170 };
        constexpr Color yellowGreen{ 154, 205, 50 };
        constexpr Color lawnGreen{ 124, 252, 0 };
        constexpr Color chartreuse{ 127, 255, 0 };
        constexpr Color lightGreen{ 144, 238, 144 };
        constexpr Color greenYellow{ 173, 255, 47 };
        constexpr Color paleGreen{ 152, 251, 152 };

        constexpr Color mistyRose{ 255, 228, 225 };
        constexpr Color antiqueWhite{ 250, 235, 215 };
        constexpr Color linen{ 250, 240, 230 };
        constexpr Color beige{ 245, 245, 220 };
        constexpr Color whiteSmoke{ 245, 245, 245 };
        constexpr Color lavenderBlush{ 255, 240, 245 };
        constexpr Color oldLace{ 253, 245, 230 };
        constexpr Color aliceBlue{ 240, 248, 255 };
        constexpr Color seashell{ 255, 245, 238 };
        constexpr Color ghostWhite{ 248, 248, 255 };
        constexpr Color honeydew{ 240, 255, 240 };
        constexpr Color floralWhite{ 255, 250, 240 };
        constexpr Color azure{ 240, 255, 255 };
        constexpr Color mintCream{ 245, 255, 250 };
        constexpr Color snow{ 255, 250, 250 };
        constexpr Color ivory{ 255, 255, 240 };
        constexpr Color white{ 255, 255, 255 };

        constexpr Color black{ 0, 0, 0 };
        constexpr Color darkSlateGray{ 47, 79, 79 };
        constexpr Color dimGray{ 105, 105, 105 };
        constexpr Color slateGray{ 112, 128, 144 };
        constexpr Color gray{ 128, 128, 128 };
        constexpr Color lightSlateGray{ 119, 136, 153 };
        constexpr Color darkGray{ 169, 169, 169 };
        constexpr Color silver{ 192, 192, 192 };
        constexpr Color lightGray{ 211, 211, 211 };
        constexpr Color gainsboro{ 220, 220, 220 };
    }
}