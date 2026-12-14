#pragma once
#include <Windows.h>
#include <string>

class Window
{
public:
    HWND hwnd;
    HINSTANCE hinstance;

    std::string name;
    int width;
    int height;

    bool keys[256]{};
    int mousex = 0;
    int mousey = 0;
    bool mouseButtons[3]{};

    void create(int window_width, int window_height, const std::string& window_name, int window_x = CW_USEDEFAULT, int window_y = CW_USEDEFAULT);
    bool processMessages();
    void updateMouse(int x, int y)
    {
        mousex = x;
        mousey = y;
    }

};
