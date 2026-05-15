#include "CursorManager.h"
#include "../../core/logging/Logger.h"
#pragma comment(lib, "d2d1.lib")

namespace multiseat::modules::cursor {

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
    m_pRenderTarget->Clear(D2D1::ColorF(0, 0.0f)); // Transparent

    // Draw a simple triangle cursor
    D2D1_POINT_2F p1 = D2D1::Point2F((float)x, (float)y);
    D2D1_POINT_2F p2 = D2D1::Point2F((float)x + 15, (float)y + 10);
    D2D1_POINT_2F p3 = D2D1::Point2F((float)x, (float)y + 20);

    // Simple line cursor for now
    m_pRenderTarget->DrawLine(p1, p2, m_pBrush.Get(), 2.0f);
    m_pRenderTarget->DrawLine(p2, p3, m_pBrush.Get(), 2.0f);
    m_pRenderTarget->DrawLine(p3, p1, m_pBrush.Get(), 2.0f);

    m_pRenderTarget->EndDraw();
}

void CursorRenderer::updatePosition(int x, int y, bool absolute) {
    if (absolute) {
        // Map 0-65535 to confinement rect
        int width = m_confineRect.right - m_confineRect.left;
        int height = m_confineRect.bottom - m_confineRect.top;
        m_posX = m_confineRect.left + (x * width) / 65535;
        m_posY = m_confineRect.top + (y * height) / 65535;
    } else {
        m_posX += x;
        m_posY += y;
    }

    // Clamp to confinement rect
    if (m_posX < m_confineRect.left) m_posX = m_confineRect.left;
    if (m_posX > m_confineRect.right) m_posX = m_confineRect.right;
    if (m_posY < m_confineRect.top) m_posY = m_confineRect.top;
    if (m_posY > m_confineRect.bottom) m_posY = m_confineRect.bottom;
}

// CursorWindow Implementation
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
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    RegisterClassW(&wc);

    m_hWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
        CLASS_NAME, L"Cursor",
        WS_POPUP,
        x, y, width, height,
        NULL, NULL, GetModuleHandle(NULL), this
    );

    if (!m_hWnd) return false;

    // Set transparency
    SetLayeredWindowAttributes(m_hWnd, 0, 255, LWA_ALPHA);
    
    m_renderer.initialize(m_hWnd);
    
    ShowWindow(m_hWnd, SW_SHOW);
    return true;
}

void CursorWindow::updatePosition(int x, int y, bool absolute) {
    m_renderer.updatePosition(x, y, absolute);
    // Redraw
    InvalidateRect(m_hWnd, NULL, FALSE);
}

void CursorWindow::setConfineRect(const RECT& rc) {
    m_renderer.setConfineRect(rc);
}

void CursorWindow::show(bool visible) {
    ShowWindow(m_hWnd, visible ? SW_SHOW : SW_HIDE);
}

void CursorWindow::handleInput(const multiseat::modules::input::InputEvent& event) {
    if (event.type == multiseat::modules::input::DeviceType::Mouse) {
        bool isAbsolute = (event.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0;
        updatePosition(event.data.mouse.lLastX, event.data.mouse.lLastY, isAbsolute);

        if (event.data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) {
            POINT pt = { m_renderer.getX(), m_renderer.getY() };
            m_virtualFocus = WindowFromPoint(pt);
            if (m_virtualFocus) {
                POINT clientPt = pt;
                ScreenToClient(m_virtualFocus, &clientPt);
                PostMessage(m_virtualFocus, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(clientPt.x, clientPt.y));
            }
        }
        if (event.data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP) {
            if (m_virtualFocus) {
                POINT pt = { m_renderer.getX(), m_renderer.getY() };
                POINT clientPt = pt;
                ScreenToClient(m_virtualFocus, &clientPt);
                PostMessage(m_virtualFocus, WM_LBUTTONUP, 0, MAKELPARAM(clientPt.x, clientPt.y));
            }
        }
        // Add more button handlers if needed...
    }
}

LRESULT CALLBACK CursorWindow::WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    CursorWindow* pThis = nullptr;
    if (uMsg == WM_NCCREATE) {
        CREATESTRUCT* pCreate = (CREATESTRUCT*)lParam;
        pThis = (CursorWindow*)pCreate->lpCreateParams;
        SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)pThis);
    } else {
        pThis = (CursorWindow*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
    }

    if (pThis) {
        switch (uMsg) {
            case WM_PAINT: {
                pThis->m_renderer.render(pThis->m_renderer.getX(), pThis->m_renderer.getY());
                ValidateRect(hWnd, NULL);
                return 0;
            }
        }
    }
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

CursorManager& CursorManager::getInstance() {
    static CursorManager instance;
    return instance;
}

void CursorManager::createCursor(int wsId, int x, int y, int w, int h) {
    auto cursor = std::make_unique<CursorWindow>(wsId);
    if (cursor->create(x, y, w, h)) {
        m_cursors[wsId] = std::move(cursor);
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

} // namespace multiseat::modules::cursor
