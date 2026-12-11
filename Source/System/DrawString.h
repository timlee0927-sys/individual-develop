#pragma once
#include "system/Sprite.h"
#include <unordered_map>
#include <string>
using namespace std;

struct Glyph
{
    int x, y;
    int width, height;
};

class DrawString
{
private:
    Sprite* fontSprite = nullptr;
    unordered_map<string, Glyph> glyphs;

public:
    void initialize();
    void finalize();
    void LoadFont(const string& jsonPath);
    void StringDraw(const RenderContext& rc, const string& text,
        float x, float y,
        float scaleX = 0, float scaleY = 0,
        float angle = 0,
        float r = 1.0f, float g = 1.0f, float b = 1.0f, float a = 1.0f);
};
