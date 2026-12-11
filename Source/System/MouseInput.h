#pragma once
#include <wtypes.h>
#include <DirectXMath.h>
#include <algorithm>
#include "System/Input.h"

class MouseInput
{
POINT center;
RECT rect;
DirectX::XMFLOAT2 delta;
bool skipNext = false;
bool isLocked = true;
bool dirty = false;
bool isOtherWin = false;

public:
    void Initialize(HWND hwnd)
    {
        getCenter(hwnd);
        //MouseLock(hwnd);

        isLocked = true;
        dirty = false;
    }

    void Finalize()
    {
        ShowCursor(TRUE);
        MouseUnlock();
    }

    static MouseInput& Instance()
    {
        static MouseInput instance;
        return instance;
    }

    void MouseLock(HWND hwnd)
    {
        getCenter(hwnd);
        LockMouseToWindow(hwnd);
        while (ShowCursor(FALSE) >= 0);
        SetCursorPos(center.x, center.y);
        skipNext = true;
        isLocked = true;
    }

    void MouseUnlock()
    {
        isLocked = false;
        dirty = true;
        ClipCursor(nullptr);
        while (ShowCursor(TRUE) < 0);
    }

    void SetMouseLock(bool islock)
    {
        if(isLocked !=islock && !isOtherWin)
        {
            isLocked = islock;
            dirty = true;
        }
    };

    void Update(HWND hwnd)
    {
        getCenter(hwnd);
        GamePad& gamePad = Input::Instance().GetGamePad();

        if (dirty)
        {
            if(isLocked)
            {
                MouseLock(hwnd);
            }
            else
            {
                MouseUnlock();
            }

            dirty = false;
        }
    }

    void setisLocked(bool locked)
    {
        isLocked = locked;
    }

    DirectX::XMFLOAT2 GetMouseMove()
    {
        if(!isLocked)
            return { 0,0 };

        if (skipNext)
        {
            skipNext = false;
            SetCursorPos(center.x, center.y);
            return { 0, 0 };
        }

        POINT mouse;
        GetCursorPos(&mouse);

        // delta
        delta.x = mouse.x - center.x;
        delta.y = mouse.y - center.y;

        // èË•q“x
        float sensitivity = 0.002f;

        delta.x *= sensitivity;
        delta.y *= sensitivity;

        //// ŒÀ§ã‰ºŠp“xi–h–|çzj
        //delta.y = std::clamp(delta.y, -DirectX::XM_PIDIV2 + 0.01f,
        //    DirectX::XM_PIDIV2 - 0.01f);

        SetCursorPos(center.x, center.y);

        return delta;
    }

    bool getIsLocked() const { return isLocked; }
    void SetisOtherWin(bool set) { isOtherWin = set; }

private:
    void getCenter(HWND hwnd)
    {
        GetClientRect(hwnd, &rect);
        center.x = (rect.right - rect.left) / 2;
        center.y = (rect.bottom - rect.top) / 2;
        ClientToScreen(hwnd, &center);
    }

    void LockMouseToWindow(HWND hwnd)
    {
        GetClientRect(hwnd, &rect);

        POINT lt = { rect.left, rect.top };
        POINT rb = { rect.right, rect.bottom };

        ClientToScreen(hwnd, &lt);
        ClientToScreen(hwnd, &rb);

        RECT clipRect = { lt.x, lt.y, rb.x, rb.y };
        ClipCursor(&clipRect);
    }

};