#define UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <wincodec.h>

enum { PET_SIZE = 200, EXIT_PET = 1 };

static BOOL chinese_ui(void) {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
}

static int pixels(int logical, UINT dpi) {
    return MulDiv(logical, dpi, USER_DEFAULT_SCREEN_DPI);
}

// Decode the embedded PNG into the premultiplied BGRA required by UpdateLayeredWindow.
static BOOL decode_pet(BYTE *bits, UINT size) {
    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(1), RT_RCDATA);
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

// The system keeps the pixels and handles hit testing for transparent areas.
static BOOL draw_pet(HWND window, POINT position, UINT dpi) {
    int side = pixels(PET_SIZE, dpi);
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
    if (image && decode_pet(bits, side)) {
        POINT origin = {0, 0};
        BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        HGDIOBJ old = SelectObject(dc, image);
        ok = UpdateLayeredWindow(window, NULL, &position, &size, dc, &origin, 0, &blend, ULW_ALPHA);
        SelectObject(dc, old);
    }
    if (image) DeleteObject(image);
    DeleteDC(dc);
    return ok;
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
    case WM_LBUTTONDOWN:
        grab.x = GET_X_LPARAM(lp);
        grab.y = GET_Y_LPARAM(lp);
        SetCapture(window);
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == window && (wp & MK_LBUTTON)) {
            POINT cursor;
            if (GetCursorPos(&cursor))
                SetWindowPos(window, NULL, cursor.x - grab.x, cursor.y - grab.y, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (GetCapture() == window) ReleaseCapture();
        return 0;
    case WM_DPICHANGED: {
        const RECT *suggested = (const RECT *)lp;
        POINT position = {suggested->left, suggested->top};
        UINT dpi = LOWORD(wp);
        // Preserve the point held on the cat when moving between different scale factors.
        if (GetCapture() == window) {
            RECT old;
            POINT cursor;
            if (GetWindowRect(window, &old) && old.right > old.left && GetCursorPos(&cursor)) {
                grab.x = MulDiv(grab.x, pixels(PET_SIZE, dpi), old.right - old.left);
                grab.y = MulDiv(grab.y, pixels(PET_SIZE, dpi), old.bottom - old.top);
                position.x = cursor.x - grab.x;
                position.y = cursor.y - grab.y;
            }
        }
        draw_pet(window, position, dpi);
        return 0;
    }
    case WM_RBUTTONUP:
        if (GetCapture() != window) show_menu(window);
        return 0;
    case WM_DESTROY:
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
    POINT position = {work.right - pixels(PET_SIZE + 24, dpi),
                      work.bottom - pixels(PET_SIZE + 12, dpi)};
    int side = pixels(PET_SIZE, dpi);
    HWND window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
                                  wc.lpszClassName, L"DesktopPet", WS_POPUP,
                                  position.x, position.y, side, side, NULL, NULL, instance, NULL);
    if (!window || !draw_pet(window, position, dpi)) return 1;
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
        CoUninitialize();
    }
    if (result)
        MessageBoxW(NULL, chinese_ui() ? L"无法显示暹罗猫桌宠。" : L"Could not display the Siamese cat.",
                    L"DesktopPet", MB_ICONERROR);
    return result;
}
