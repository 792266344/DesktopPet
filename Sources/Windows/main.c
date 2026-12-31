#define UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <stdlib.h>
#include <string.h>
#include "../Interaction.h"

enum { EXIT_PET = 1, ANIMATION_TIMER = 1, FETCH_TIMER = 2 };

static BOOL chinese_ui(void) {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
}

static int pixels(int logical, UINT dpi) {
    return MulDiv(logical, dpi, USER_DEFAULT_SCREEN_DPI);
}

// Decode the embedded PNG into the premultiplied BGRA required by UpdateLayeredWindow.
static BOOL decode_image(WORD id, BYTE *bits, UINT size) {
    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!resource) return FALSE;
    const BYTE *png = LockResource(LoadResource(NULL, resource));
    if (!png) return FALSE;
    IStream *stream = SHCreateMemStream(png, SizeofResource(NULL, resource));
    if (!stream) return FALSE;

    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapSource *source = NULL;
    IWICBitmapScaler *scaler = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                  &IID_IWICImagingFactory, (void **)&factory);
    if (SUCCEEDED(hr))
        hr = IWICImagingFactory_CreateDecoderFromStream(factory, stream, NULL,
                                                        WICDecodeMetadataCacheOnLoad, &decoder);
    if (SUCCEEDED(hr))
        hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
    if (SUCCEEDED(hr))
        hr = WICConvertBitmapSource(&GUID_WICPixelFormat32bppPBGRA, (IWICBitmapSource *)frame, &source);
    if (SUCCEEDED(hr))
        hr = IWICImagingFactory_CreateBitmapScaler(factory, &scaler);
    if (SUCCEEDED(hr))
        hr = IWICBitmapScaler_Initialize(scaler, source, size, size, WICBitmapInterpolationModeFant);
    if (SUCCEEDED(hr))
        hr = IWICBitmapScaler_CopyPixels(scaler, NULL, size * 4, size * size * 4, bits);

    if (scaler) IWICBitmapScaler_Release(scaler);
    if (source) IWICBitmapSource_Release(source);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (factory) IWICImagingFactory_Release(factory);
    IStream_Release(stream);
    return SUCCEEDED(hr);
}

// Retain decoded pixels across ticks. Only a DPI change requires decoding again.
typedef struct {
    int side, tile, sourceTile;
    BYTE *cat, *atlas, *run, *toy, *ground;
} Images;

static Images images;
static int frame;
static BOOL rightEye, holdingBand;
static int chosenEye;
static ULONGLONG started;

static enum { IDLE, HOLDING, FETCHING } mode;
static Fetch game;
static FetchFrame animation;
static HWND plugWindow, guideWindow, groundWindow;
static POINT home, pressed;
static BOOL aimChanged;
static RECT monitor;
static UINT32 touchId;

static BOOL load_images(UINT dpi) {
    int side = pixels(PetSize, dpi);
    int tile = pixels(TileSize, dpi);
    if (side == images.side && tile == images.tile) return TRUE;
    // Cap the cache at the artwork's native 2x resolution on large displays.
    int sourceTile = min(tile, TileSize * 2);
    int atlasSide = sourceTile * TilesPerRow;
    BYTE *cat = malloc((size_t)side * side * 4);
    BYTE *atlas = malloc((size_t)atlasSide * atlasSide * 4);
    int runSide = RunGrid * side;
    BYTE *run = malloc((size_t)runSide * runSide * 4);
    BYTE *toy = malloc(ToySize * ToySize * 4);
    BYTE *ground = malloc((size_t)side * side * 4);
    if (!cat || !atlas || !run || !toy || !ground ||
        !decode_image(1, cat, side) || !decode_image(2, atlas, atlasSide) ||
        !decode_image(3, run, runSide) || !decode_image(4, toy, ToySize) ||
        !decode_image(5, ground, side)) {
        free(ground);
        free(run);
        free(toy);
        free(cat);
        free(atlas);
        return FALSE;
    }
    free(images.cat);
    free(images.atlas);
    free(images.run);
    free(images.toy);
    free(images.ground);
    images = (Images){side, tile, sourceTile, cat, atlas, run, toy, ground};
    return TRUE;
}

static void compose(BYTE *bits, HWND window) {
    int side = images.side, tile = images.tile, src = images.sourceTile;
    ToyCanvas canvas = {bits, side, images.toy};
    if (window == plugWindow || window == guideWindow) {
        toyOverlay(canvas, game, animation, window == plugWindow ? 1 : 2);
        return;
    }
    if (window != groundWindow && mode == FETCHING) {
        if (animation.pose < 0) {
            memcpy(bits, images.cat, (size_t)side * side * 4);
            return;
        }
        int pose = animation.pose;
        for (int y = 0; y < side; y++) {
            const BYTE *row = images.run + 4 * side *
                ((pose / RunGrid * side + y) * RunGrid + pose % RunGrid);
            BYTE *out = bits + 4 * y * side;
            if (!animation.flip) memcpy(out, row, side * 4);
            else for (int x = 0; x < side; x++)
                memcpy(out + x * 4, row + (side - 1 - x) * 4, 4);
        }
        return;
    }
    BOOL showCat = window != groundWindow;
    BOOL showPlug = mode == IDLE || holdingBand;
    memcpy(bits, images.ground, (size_t)side * side * 4);
    toyFloor(canvas, showCat, frame <= 4 || frame >= 51, mode != FETCHING);
    if (showCat) {
        for (int i = 0; i < side * side * 4; i += 4)
            if (images.cat[i + 3]) toyOver(bits + i, images.cat + i);
    }
    if (showPlug) toySprite(canvas, 1, PlugX, PlugY, PlugTilt);
    const BYTE *top = images.atlas + 4 * src * (frame % TilesPerRow +
                      (frame / TilesPerRow) * src * TilesPerRow);
    for (int y = 0; y < tile; y++) {
        const BYTE *row = top + 4 * (y * src / tile) * src * TilesPerRow;
        BYTE *out = bits + 4 * (side - tile + y) * side;
        for (int x = 0; x < tile; x++, out += 4) {
            const BYTE *in = row + 4 * (x * src / tile);
            if (!in[3]) continue;
            toyOver(out, in);
        }
    }
    if (holdingBand && animation.hand) toyBandGuide(canvas, chosenEye);
}

// The system keeps the pixels and handles hit testing for transparent areas.
static BOOL draw_pet(HWND window, POINT *position) {
    int side = images.side;
    SIZE size = {side, side};
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = side;
    info.bmiHeader.biHeight = -side; // top-down rows
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) return FALSE;
    HBITMAP image = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    BOOL ok = FALSE;
    if (image) {
        compose(bits, window);
        POINT origin = {0, 0};
        BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        HGDIOBJ old = SelectObject(dc, image);
        ok = UpdateLayeredWindow(window, NULL, position, &size, dc, &origin, 0, &blend, ULW_ALPHA);
        SelectObject(dc, old);
    }
    if (image) DeleteObject(image);
    DeleteDC(dc);
    return ok;
}

static POINT from_home(double x, double y) {
    return (POINT){home.x + (LONG)round(x * images.side / PetSize),
                   home.y + (LONG)round(y * images.side / PetSize)};
}

static void overlay(HWND window, PetPoint center) {
    POINT position = from_home(center.x - 100, center.y - 100);
    draw_pet(window, &position);
    if (!IsWindowVisible(window)) ShowWindow(window, SW_SHOWNOACTIVATE);
}

static void end_interaction(HWND window) {
    KillTimer(window, FETCH_TIMER);
    mode = IDLE;
    holdingBand = FALSE;
    frame = 0;
    ShowWindow(groundWindow, SW_HIDE);
    touchId = 0;
    if (GetCapture() == window) ReleaseCapture();
    ShowWindow(guideWindow, SW_HIDE);
    ShowWindow(plugWindow, SW_HIDE);
    draw_pet(window, &home);
}

static void update_fetch(HWND window, ULONGLONG now) {
    double elapsed = (double)(now - started);
    if (mode == HOLDING) {
        if (!aimChanged && animation.charge == 1) return;
        aimChanged = FALSE;
        animation = petHold(elapsed);
        if (holdingBand) {
            frame = petStretch(elapsed);
            draw_pet(window, NULL);
            return;
        }
    } else {
        animation = petFetch(game, elapsed);
        if (animation.done) {
            end_interaction(window);
            return;
        }
        POINT position = from_home(animation.cat.x, animation.cat.y);
        draw_pet(window, &position);
    }
    overlay(plugWindow, animation.plug);
    if (animation.aiming && animation.hand && game.aimed)
        overlay(guideWindow, game.target);
    else if (animation.hand == 2)
        overlay(guideWindow, (PetPoint){PlugX, PlugY});
    else if (IsWindowVisible(guideWindow))
        ShowWindow(guideWindow, SW_HIDE);
}

static void aim_at(POINT cursor) {
    double unit = (double)PetSize / images.side;
    aimChanged = TRUE;
    if (holdingBand) {
        chosenEye = petEye((cursor.x - pressed.x) * unit, (cursor.y - pressed.y) * unit);
        return;
    }
    game = petAim((cursor.x - pressed.x) * unit, (cursor.y - pressed.y) * unit,
                  (monitor.left - home.x) * unit, (monitor.top - home.y) * unit,
                  (monitor.right - home.x) * unit, (monitor.bottom - home.y) * unit);
}

static void hold_toy(HWND window, POINT cursor, UINT32 pointer, BOOL band) {
    RECT bounds;
    MONITORINFO info = {0};
    info.cbSize = sizeof(info);
    HMONITOR screen = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    if (!GetWindowRect(window, &bounds) || !GetMonitorInfoW(screen, &info) ||
        !SetTimer(window, FETCH_TIMER, 16, NULL)) return;
    monitor = info.rcMonitor;
    home = (POINT){bounds.left, bounds.top};
    mode = HOLDING;
    holdingBand = band;
    pressed = cursor;
    touchId = pointer;
    if (!pointer) SetCapture(window);
    started = GetTickCount64();
    aim_at(cursor);
    if (!band) draw_pet(window, NULL);
    update_fetch(window, started);
}

static void release_toy(HWND window, POINT cursor) {
    aim_at(cursor);
    ULONGLONG now = GetTickCount64();
    if (holdingBand) {
        BOOL fire = now - started >= HoldMs && chosenEye >= 0;
        KillTimer(window, FETCH_TIMER);
        holdingBand = FALSE;
        mode = IDLE;
        touchId = 0;
        if (GetCapture() == window) ReleaseCapture();
        frame = 0;
        if (fire && SetTimer(window, ANIMATION_TIMER, 20, NULL)) {
            rightEye = chosenEye;
            started = now;
            frame = petFrame(ReleaseMs, rightEye);
        }
        draw_pet(window, NULL);
        return;
    }
    if (now - started < HoldMs || !game.aimed) {
        end_interaction(window);
        return;
    }
    mode = FETCHING;
    // The meadow and elastic stay behind as the cat leaves the launch site.
    draw_pet(groundWindow, &home);
    SetWindowPos(groundWindow, window, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
    touchId = 0;
    if (GetCapture() == window) ReleaseCapture();
    started = now;
    update_fetch(window, now);
}

static void show_menu(HWND window) {
    POINT cursor;
    if (!GetCursorPos(&cursor)) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, EXIT_PET, chinese_ui() ? L"退出桌宠" : L"Exit DesktopPet");
    SetForegroundWindow(window);
    UINT choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                 cursor.x, cursor.y, 0, window, NULL);
    DestroyMenu(menu);
    if (choice == EXIT_PET) DestroyWindow(window);
}

static LRESULT CALLBACK pet_proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    static POINT grab;
    switch (message) {
    case WM_POINTERDOWN:
    case WM_POINTERUPDATE:
    case WM_POINTERUP: {
        UINT32 id = GET_POINTERID_WPARAM(wp);
        POINTER_INFO pointer;
        if (!GetPointerInfo(id, &pointer) || pointer.pointerType == PT_MOUSE) break;
        POINT cursor = pointer.ptPixelLocation;
        if (message == WM_POINTERDOWN && mode == IDLE && !frame) {
            POINT client = cursor;
            ScreenToClient(window, &client);
            double scale = (double)PetSize / images.side;
            BOOL band = petHitsBand(client.x * scale, client.y * scale);
            if (!band && !petHitsPlug(client.x * scale, client.y * scale)) break;
            hold_toy(window, cursor, id, band);
        } else if (mode == HOLDING && touchId == id) {
            if (pointer.pointerFlags & POINTER_FLAG_CANCELED) end_interaction(window);
            else if (message == WM_POINTERUP) release_toy(window, cursor);
            else aim_at(cursor);
        } else break;
        return 0;
    }
    case WM_POINTERCAPTURECHANGED:
        if (mode == HOLDING && GET_POINTERID_WPARAM(wp) == touchId) end_interaction(window);
        break;
    case WM_LBUTTONDOWN: {
        if (mode != IDLE) return 0;
        grab.x = GET_X_LPARAM(lp);
        grab.y = GET_Y_LPARAM(lp);
        double scale = (double)PetSize / images.side;
        BOOL band = petHitsBand(grab.x * scale, grab.y * scale);
        if (band || petHitsPlug(grab.x * scale, grab.y * scale)) {
            POINT cursor = grab;
            if (!frame && ClientToScreen(window, &cursor)) hold_toy(window, cursor, 0, band);
        } else {
            SetCapture(window);
        }
        return 0;
    }
    case WM_TIMER: {
        if (wp == FETCH_TIMER && mode != IDLE) {
            update_fetch(window, GetTickCount64());
            return 0;
        }
        if (wp != ANIMATION_TIMER || !frame) break;
        ULONGLONG ms = GetTickCount64() - started;
        int next = petFrame(ReleaseMs + (int)min(ms, 3000ULL), rightEye);
        if (!next) KillTimer(window, ANIMATION_TIMER);
        if (next != frame) {
            frame = next;
            draw_pet(window, NULL);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (GetCapture() == window && (wp & MK_LBUTTON)) {
            POINT cursor;
            if (mode == HOLDING) {
                cursor = (POINT){GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                if (ClientToScreen(window, &cursor)) aim_at(cursor);
            } else if (GetCursorPos(&cursor))
                SetWindowPos(window, NULL, cursor.x - grab.x, cursor.y - grab.y, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (mode == HOLDING && !touchId) end_interaction(window);
        break;
    case WM_CANCELMODE:
    case WM_DISPLAYCHANGE:
        if (mode != IDLE) end_interaction(window);
        break;
    case WM_LBUTTONUP:
        if (mode == HOLDING && !touchId) {
            POINT cursor = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ClientToScreen(window, &cursor);
            release_toy(window, cursor);
            return 0;
        }
        if (GetCapture() == window) ReleaseCapture();
        return 0;
    case WM_DPICHANGED: {
        if (mode != IDLE) return 0;
        const RECT *suggested = (const RECT *)lp;
        POINT position = {suggested->left, suggested->top};
        UINT dpi = LOWORD(wp);
        // Preserve the point held on the cat when moving between different scale factors.
        if (GetCapture() == window) {
            RECT old;
            POINT cursor;
            if (GetWindowRect(window, &old) && old.right > old.left && GetCursorPos(&cursor)) {
                grab.x = MulDiv(grab.x, pixels(PetSize, dpi), old.right - old.left);
                grab.y = MulDiv(grab.y, pixels(PetSize, dpi), old.bottom - old.top);
                position.x = cursor.x - grab.x;
                position.y = cursor.y - grab.y;
            }
        }
        if (load_images(dpi)) draw_pet(window, &position);
        return 0;
    }
    case WM_RBUTTONUP:
        if (mode != HOLDING && GetCapture() != window) show_menu(window);
        return 0;
    case WM_DESTROY:
        if (groundWindow) DestroyWindow(groundWindow);
        KillTimer(window, ANIMATION_TIMER);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}

static int run_pet(HINSTANCE instance) {
    WNDCLASSW wc = {0};
    wc.hInstance = instance;
    wc.lpszClassName = L"DesktopPet";
    wc.lpfnWndProc = pet_proc;
    wc.hCursor = LoadCursorW(NULL, IDC_HAND);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    RECT work;
    if (!RegisterClassW(&wc) || !SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) return 1;

    UINT dpi = GetDpiForSystem();
    POINT position = {work.right - pixels(PetSize + 24, dpi),
                      work.bottom - pixels(PetSize + 12, dpi)};
    int side = pixels(PetSize, dpi);
    HWND window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
                                  wc.lpszClassName, L"DesktopPet", WS_POPUP,
                                  position.x, position.y, side, side, NULL, NULL, instance, NULL);
    if (!window || !load_images(dpi) || !draw_pet(window, &position)) return 1;
    // Owned, click-through layers keep the toy above the pet during a catch.
    DWORD style = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    plugWindow = CreateWindowExW(style, L"STATIC", NULL, WS_POPUP, 0, 0, side, side,
                                 window, NULL, instance, NULL);
    guideWindow = CreateWindowExW(style, L"STATIC", NULL, WS_POPUP, 0, 0, side, side,
                                  window, NULL, instance, NULL);
    groundWindow = CreateWindowExW(style | WS_EX_TOPMOST, L"STATIC", NULL, WS_POPUP,
                                    0, 0, side, side, NULL, NULL, instance, NULL);
    if (!plugWindow || !guideWindow || !groundWindow) return 1;
    ShowWindow(window, SW_SHOWNOACTIVATE);
    MSG msg;
    int status;
    while ((status = GetMessageW(&msg, NULL, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return status == -1;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show) {
    (void)previous;
    (void)args;
    (void)show;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int result = 1;
    if (SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {
        result = run_pet(instance);
        free(images.cat);
        free(images.atlas);
        free(images.run);
        free(images.toy);
        free(images.ground);
        CoUninitialize();
    }
    if (result)
        MessageBoxW(NULL, chinese_ui() ? L"无法显示暹罗猫桌宠。" : L"Could not display the Siamese cat.",
                    L"DesktopPet", MB_ICONERROR);
    return result;
}
