#include "CursorManager.h"
#include "../../core/logging/Logger.h"
#pragma comment(lib, "d2d1.lib")

namespace multiseat::modules::cursor {

namespace {

HWND resolveTargetAtPoint(POINT screenPt) {
    HWND hWnd = WindowFromPoint(screenPt);
    if (!hWnd) return nullptr;

    HWND root = GetAncestor(hWnd, GA_ROOT);
    if (!root) root = hWnd;

    POINT clientPt = screenPt;
    ScreenToClient(root, &clientPt);
    HWND child = ChildWindowFromPointEx(root, clientPt, CWP_SKIPINVISIBLE);
    return child ? child : root;
}

void postMouseButton(HWND target, UINT msg, WPARAM wParam, POINT screenPt) {
    if (!target) return;
    POINT clientPt = screenPt;
    ScreenToClient(target, &clientPt);
    PostMessage(target, msg, wParam, MAKELPARAM(clientPt.x, clientPt.y));
}

} // namespace

CursorRenderer::CursorRenderer() {}
CursorRenderer::~CursorRenderer() {}

bool CursorRenderer::initialize(HWND hWnd) {
    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), NULL, (void**)&m_pFactory);
    if (FAILED(hr)) return false;

    RECT rc;
    GetClientRect(hWnd, &rc);

    hr = m_pFactory->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        D2D1::HwndRenderTargetProperties(hWnd, D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top)),
        &m_pRenderTarget
    );

    if (FAILED(hr)) return false;

    m_pRenderTarget->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &m_pBrush);
    return true;
}

void CursorRenderer::render(int x, int y) {
    if (!m_pRenderTarget) return;

    m_pRenderTarget->BeginDraw();
    m_pRenderTarget->Clear(D2D1::ColorF(0, 0.0f));

    D2D1_POINT_2F p1 = D2D1::Point2F(static_cast<float>(x), static_cast<float>(y));
    D2D1_POINT_2F p2 = D2D1::Point2F(static_cast<float>(x) + 15.0f, static_cast<float>(y) + 10.0f);
    D2D1_POINT_2F p3 = D2D1::Point2F(static_cast<float>(x), static_cast<float>(y) + 20.0f);

    m_pRenderTarget->DrawLine(p1, p2, m_pBrush.Get(), 2.0f);
    m_pRenderTarget->DrawLine(p2, p3, m_pBrush.Get(), 2.0f);
    m_pRenderTarget->DrawLine(p3, p1, m_pBrush.Get(), 2.0f);

    m_pRenderTarget->EndDraw();
}

void CursorRenderer::updatePosition(int x, int y, bool absolute) {
    if (absolute) {
        int width = m_confineRect.right - m_confineRect.left;
        int height = m_confineRect.bottom - m_confineRect.top;
        if (width <= 0) width = 1;
        if (height <= 0) height = 1;
        m_posX = m_confineRect.left + (x * width) / 65535;
        m_posY = m_confineRect.top + (y * height) / 65535;
    } else {
        m_posX += x;
        m_posY += y;
    }

    if (m_posX < m_confineRect.left) m_posX = m_confineRect.left;
    if (m_posX > m_confineRect.right) m_posX = m_confineRect.right;
    if (m_posY < m_confineRect.top) m_posY = m_confineRect.top;
    if (m_posY > m_confineRect.bottom) m_posY = m_confineRect.bottom;
}

CursorWindow::CursorWindow(int workstationId) : m_wsId(workstationId) {}
CursorWindow::~CursorWindow() {
    if (m_hWnd) DestroyWindow(m_hWnd);
}

bool CursorWindow::create(int x, int y, int width, int height) {
    const wchar_t* CLASS_NAME = L"MultiseatCursorWindow";

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassW(&wc);

    m_monitorOriginX = x;
    m_monitorOriginY = y;

    m_hWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
        CLASS_NAME, L"Cursor",
        WS_POPUP,
        x, y, width, height,
        NULL, NULL, GetModuleHandle(NULL), this
    );

    if (!m_hWnd) return false;

    SetLayeredWindowAttributes(m_hWnd, RGB(0, 0, 0), 0, LWA_COLORKEY);

    m_renderer.initialize(m_hWnd);
    RECT rc = { 0, 0, width, height };
    setConfineRect(rc);

    ShowWindow(m_hWnd, SW_SHOW);
    return true;
}

POINT CursorWindow::getScreenPoint() const {
    POINT pt = { m_renderer.getX(), m_renderer.getY() };
    ClientToScreen(m_hWnd, &pt);
    return pt;
}

void CursorWindow::updatePosition(int x, int y, bool absolute) {
    m_renderer.updatePosition(x, y, absolute);
    InvalidateRect(m_hWnd, NULL, FALSE);
}

void CursorWindow::setConfineRect(const RECT& rc) {
    m_renderer.setConfineRect(rc);
}

void CursorWindow::show(bool visible) {
    ShowWindow(m_hWnd, visible ? SW_SHOW : SW_HIDE);
}

void CursorWindow::handleInput(const multiseat::modules::input::InputEvent& event) {
    if (event.type != multiseat::modules::input::DeviceType::Mouse) return;

    bool moved = (event.data.mouse.lLastX != 0 || event.data.mouse.lLastY != 0);
    bool isAbsolute = (event.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0;
    if (moved) {
        updatePosition(event.data.mouse.lLastX, event.data.mouse.lLastY, isAbsolute);
    }

    POINT screenPt = getScreenPoint();
    const auto& mouse = event.data.mouse;

    if (mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) {
        m_virtualFocus = resolveTargetAtPoint(screenPt);
        postMouseButton(m_virtualFocus, WM_LBUTTONDOWN, MK_LBUTTON, screenPt);
    }
    if (mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP) {
        postMouseButton(m_virtualFocus, WM_LBUTTONUP, 0, screenPt);
    }
    if (mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN) {
        m_virtualFocus = resolveTargetAtPoint(screenPt);
        postMouseButton(m_virtualFocus, WM_RBUTTONDOWN, MK_RBUTTON, screenPt);
    }
    if (mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_UP) {
        postMouseButton(m_virtualFocus, WM_RBUTTONUP, 0, screenPt);
    }
    if (mouse.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_DOWN) {
        m_virtualFocus = resolveTargetAtPoint(screenPt);
        postMouseButton(m_virtualFocus, WM_MBUTTONDOWN, MK_MBUTTON, screenPt);
    }
    if (mouse.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_UP) {
        postMouseButton(m_virtualFocus, WM_MBUTTONUP, 0, screenPt);
    }
    if (mouse.usButtonFlags & RI_MOUSE_WHEEL) {
        if (!m_virtualFocus) {
            m_virtualFocus = resolveTargetAtPoint(screenPt);
        }
        if (m_virtualFocus) {
            POINT clientPt = screenPt;
            ScreenToClient(m_virtualFocus, &clientPt);
            short wheelDelta = static_cast<short>(mouse.usButtonData);
            PostMessage(m_virtualFocus, WM_MOUSEWHEEL, MAKEWPARAM(0, wheelDelta), MAKELPARAM(clientPt.x, clientPt.y));
        }
    }

    if (moved && m_virtualFocus) {
        POINT clientPt = screenPt;
        ScreenToClient(m_virtualFocus, &clientPt);
        PostMessage(m_virtualFocus, WM_MOUSEMOVE, 0, MAKELPARAM(clientPt.x, clientPt.y));
    }
}

LRESULT CALLBACK CursorWindow::WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    CursorWindow* pThis = nullptr;
    if (uMsg == WM_NCCREATE) {
        CREATESTRUCT* pCreate = reinterpret_cast<CREATESTRUCT*>(lParam);
        pThis = reinterpret_cast<CursorWindow*>(pCreate->lpCreateParams);
        SetWindowLongPtr(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
    } else {
        pThis = reinterpret_cast<CursorWindow*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));
    }

    if (pThis && uMsg == WM_PAINT) {
        pThis->m_renderer.render(pThis->m_renderer.getX(), pThis->m_renderer.getY());
        ValidateRect(hWnd, NULL);
        return 0;
    }
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

CursorManager& CursorManager::getInstance() {
    static CursorManager instance;
    return instance;
}

void CursorManager::destroyAllCursors() {
    m_cursors.clear();
}

void CursorManager::createCursor(int wsId, int x, int y, int w, int h) {
    if (m_cursors.find(wsId) != m_cursors.end()) return;
    auto cursor = std::make_unique<CursorWindow>(wsId);
    if (cursor->create(x, y, w, h)) {
        m_cursors[wsId] = std::move(cursor);
        multiseat::core::Logger::getInstance().info(
            "Virtual cursor created for WS " + std::to_string(wsId) +
            " at " + std::to_string(x) + "," + std::to_string(y));
    }
}

void CursorManager::handleInput(int wsId, const multiseat::modules::input::InputEvent& event) {
    auto it = m_cursors.find(wsId);
    if (it != m_cursors.end()) {
        it->second->handleInput(event);
    }
}

HWND CursorManager::getVirtualFocus(int wsId) {
    auto it = m_cursors.find(wsId);
    if (it != m_cursors.end()) {
        return it->second->getVirtualFocus();
    }
    return nullptr;
}

CursorWindow* CursorManager::getCursor(int wsId) {
    auto it = m_cursors.find(wsId);
    return (it != m_cursors.end()) ? it->second.get() : nullptr;
}

} // namespace multiseat::modules::cursor
