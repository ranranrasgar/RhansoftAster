#pragma once
#include <windows.h>
#include <d2d1.h>
#include <wrl.h>

namespace multiseat::modules::cursor {

using Microsoft::WRL::ComPtr;

class CursorRenderer {
public:
    CursorRenderer();
    ~CursorRenderer();

    bool initialize(HWND hWnd);
    void render(int x, int y);
    void updatePosition(int deltaX, int deltaY);
    void setConfineRect(const RECT& rc) { m_confineRect = rc; }

    int getX() const { return m_posX; }
    int getY() const { return m_posY; }

private:
    ComPtr<ID2D1Factory> m_pFactory;
    ComPtr<ID2D1HwndRenderTarget> m_pRenderTarget;
    ComPtr<ID2D1SolidColorBrush> m_pBrush;

    int m_posX = 100;
    int m_posY = 100;
    RECT m_confineRect = { -10000, -10000, 10000, 10000 };
};

class CursorWindow {
public:
    CursorWindow(int workstationId);
    ~CursorWindow();

    bool create(int x, int y, int width, int height);
    void updatePosition(int deltaX, int deltaY);
    void setConfineRect(const RECT& rc);
    void show(bool visible);

private:
    static LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    
    HWND m_hWnd = nullptr;
    int m_wsId;
    CursorRenderer m_renderer;
};

} // namespace multiseat::modules::cursor
