#include "DrawString.h"

#include <fstream>
#include "json.hpp"
using namespace nlohmann;

std::vector<std::string> Utf8Split(const std::string& s)
{
    std::vector<std::string> out;
    size_t i = 0;
    while (i < s.size())
    {
        unsigned char c = s[i];
        size_t len = 1;

        if ((c & 0x80) == 0) len = 1;          // ASCII
        else if ((c & 0xE0) == 0xC0) len = 2;  // 2 bytes
        else if ((c & 0xF0) == 0xE0) len = 3;  // 3 bytes
        else if ((c & 0xF8) == 0xF0) len = 4;  // 4 bytes

        out.push_back(s.substr(i, len));
        i += len;
    }
    return out;
}

void DrawString::initialize()
{
    fontSprite = new Sprite("Data/Font/font.png");
}

void DrawString::finalize()
{
    if (fontSprite != nullptr)
    {
        delete fontSprite;
        fontSprite = nullptr;
    }
}

void DrawString::LoadFont(const string& jsonPath)
{
    ifstream ifs(jsonPath);
    json j;
    ifs >> j;
    for (auto& [key,val] : j.items())
    {
        string c = key;
        int x = val["x"];
        int y = val["y"];
        int w = val["w"];
        int h = val["h"];

        glyphs[c] = { x, y, w, h };
    }
        ifs.close();
}

void DrawString::StringDraw(const RenderContext& rc, const string& text, float x, float y,
    float scaleX, float scaleY,
    float angle,
    float r, float b, float g, float a)
{
    float cursorX = x;

    auto chars = Utf8Split(text);

    for (const string& c : chars)
    {
        auto itGlyph = glyphs.find(c);
        if (itGlyph == glyphs.end()) continue;

        const Glyph& glyph = itGlyph->second;


        fontSprite->Render(rc,
            cursorX, y,
            0,
            (float)glyph.width + scaleX, (float)glyph.height + scaleY,
            1, 1,
            (float)glyph.x, (float)glyph.y,
            (float)glyph.width  , (float)glyph.height ,
            angle,
            r, g, b, a
        );

        cursorX += glyph.width;
    }
}
