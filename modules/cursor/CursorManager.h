#pragma once
#include <windows.h>
#include <d2d1.h>
#include <wrl.h>
#include <map>
#include <memory>
#include "../input/InputRouter.h"

namespace multiseat::modules::cursor {

using Microsoft::WRL::ComPtr;

class CursorRenderer {
public:
    CursorRenderer();
    ~CursorRenderer();

    bool initialize(HWND hWnd);
    void render(int x, int y);
    void updatePosition(int x, int y, bool absolute);
    void setConfineRect(const RECT& rc) { m_confineRect = rc; }

    int getX() const { return m_posX; }
    int getY() const { return m_posY; }

private:
    ComPtr<ID2D1Factory> m_pFactory;
    ComPtr<ID2D1HwndRenderTarget> m_pRenderTarget;
    ComPtr<ID2D1SolidColorBrush> m_pBrush;

    int m_posX = 100;
    int m_posY = 100;
    RECT m_confineRect = { 0, 0, 0, 0 };
};

class CursorWindow {
public:
    CursorWindow(int workstationId);
    ~CursorWindow();

    bool create(int x, int y, int width, int height);
    void updatePosition(int x, int y, bool absolute);
    void setConfineRect(const RECT& rc);
    void show(bool visible);
    void handleInput(const multiseat::modules::input::InputEvent& event);
    HWND getVirtualFocus() const { return m_virtualFocus; }
    HWND getHWnd() const { return m_hWnd; }
    int getX() const { return m_renderer.getX(); }
    int getY() const { return m_renderer.getY(); }
    POINT getScreenPoint() const;
    void setVirtualFocus(HWND hwnd) { m_virtualFocus = hwnd; }

private:
    static LRESULT CALLBACK WindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    
    HWND m_hWnd = nullptr;
    HWND m_virtualFocus = nullptr;
    int m_wsId;
    int m_monitorOriginX = 0;
    int m_monitorOriginY = 0;
    CursorRenderer m_renderer;
};

class CursorManager {
public:
    static CursorManager& getInstance();
    void createCursor(int wsId, int x, int y, int w, int h);
    void destroyAllCursors();
    void handleInput(int wsId, const multiseat::modules::input::InputEvent& event);
    HWND getVirtualFocus(int wsId);
    CursorWindow* getCursor(int wsId);

private:
    CursorManager() = default;
    std::map<int, std::unique_ptr<CursorWindow>> m_cursors;
};

} // namespace multiseat::modules::cursor
