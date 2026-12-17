#pragma once

#include <QColor>

class QApplication;

namespace d50::ui {

// Graphite and gold, the palette the Python interface is moving to. All colours are
// opaque and reach at least 4.5:1 for text on their usual surface.
namespace theme {
inline constexpr QColor background{0x11, 0x13, 0x17};
inline constexpr QColor panel{0x17, 0x1A, 0x20};
inline constexpr QColor card{0x22, 0x27, 0x30};
inline constexpr QColor field{0x10, 0x13, 0x18};
inline constexpr QColor border{0x3A, 0x41, 0x4C};
inline constexpr QColor text{0xEE, 0xF1, 0xF5};
inline constexpr QColor muted{0x9A, 0xA2, 0xAF};
inline constexpr QColor disabled{0x78, 0x81, 0x8F};
inline constexpr QColor gold{0xD7, 0xB3, 0x6B};
inline constexpr QColor ink{0x17, 0x17, 0x17};
inline constexpr QColor selection{0x51, 0x42, 0x29};
inline constexpr QColor blue{0x8D, 0xA6, 0xC4};
inline constexpr QColor red{0xF3, 0x8B, 0x93};
inline constexpr QColor green{0x8F, 0xCB, 0x9B};
}  // namespace theme

void apply_theme(QApplication& application);

}  // namespace d50::ui
