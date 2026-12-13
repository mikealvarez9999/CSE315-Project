#include <windows.h>
#include <stdio.h>
#include <string.h>

#define HOTKEY_ID 1

int main(void) {
    // Register Ctrl + Shift + Q as a global emergency exit hotkey
    if (!RegisterHotKey(NULL, HOTKEY_ID, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'Q')) {
        printf("Failed to register hotkey Ctrl+Shift+Q (already in use?).\n");
        return 1;
    }

    // Get primary monitor width and height
    int screen_w = GetSystemMetrics(SM_CXSCREEN);
    int screen_h = GetSystemMetrics(SM_CYSCREEN);

    // Centered 50% safe-zone box (25% to 75% on both axes)
    RECT box;
    box.left   = screen_w / 4;
    box.top    = screen_h / 4;
    box.right  = box.left + (screen_w / 2);
    box.bottom = box.top + (screen_h / 2);

    printf("Cursor Prison running...\n");
    printf("Target: Notepad or Calculator\n");
    printf("Safe Zone: (%ld, %ld) to (%ld, %ld)\n", box.left, box.top, box.right, box.bottom);
    printf("Press Ctrl + Shift + Q anytime to unlock and exit.\n");

    int is_locked = 0;
    MSG msg;

    while (1) {
        // Check if Ctrl + Shift + Q was pressed
        if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_HOTKEY && msg.wParam == HOTKEY_ID) {
                printf("Emergency hotkey pressed. Unlocking cursor and exiting.\n");
                break;
            }
        }

        // Check active foreground window title
        HWND fg = GetForegroundWindow();
        char title[256] = "";
        if (fg != NULL) {
            GetWindowTextA(fg, title, sizeof(title));
        }

        // Match target window (Notepad or Calculator)
        if (strstr(title, "Notepad") != NULL || strstr(title, "Calculator") != NULL) {
            if (!is_locked) {
                ClipCursor(&box);
                is_locked = 1;
            }

            // If cursor hits or crosses the box edge, push it inward by 10 pixels
            POINT pt;
            if (GetCursorPos(&pt)) {
                int moved = 0;
                if (pt.x <= box.left)       { pt.x = box.left + 10;   moved = 1; }
                if (pt.x >= box.right - 1)  { pt.x = box.right - 10;  moved = 1; }
                if (pt.y <= box.top)        { pt.y = box.top + 10;    moved = 1; }
                if (pt.y >= box.bottom - 1) { pt.y = box.bottom - 10; moved = 1; }

                if (moved) {
                    SetCursorPos(pt.x, pt.y);
                }
            }
        } else {
            // Target window is not active, so unlock the cursor
            if (is_locked) {
                ClipCursor(NULL);
                is_locked = 0;
            }
        }

        // Sleep 10 ms so the loop does not spin CPU at 100%
        Sleep(10);
    }

    // Always unlock cursor and unregister hotkey before exiting
    ClipCursor(NULL);
    UnregisterHotKey(NULL, HOTKEY_ID);
    return 0;
}
