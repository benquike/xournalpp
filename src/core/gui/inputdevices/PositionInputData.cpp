#include "PositionInputData.h"

auto PositionInputData::isShiftDown() const -> bool { return state & GDK_SHIFT_MASK; }

auto PositionInputData::isControlDown() const -> bool { return state & GDK_CONTROL_MASK; }

#if GDK_MAJOR_VERSION == 3
auto PositionInputData::isAltDown() const -> bool { return state & GDK_MOD1_MASK; }
#else
auto PositionInputData::isAltDown() const -> bool { return state & GDK_ALT_MASK; }
#endif
