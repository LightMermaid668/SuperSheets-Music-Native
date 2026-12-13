#include <qt_windows.h>

// Keep Windows SDK macros out of the reader and the test translation unit.
bool windowsReduceMotionEnabled() {
    BOOL enabled = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) && !enabled;
}
