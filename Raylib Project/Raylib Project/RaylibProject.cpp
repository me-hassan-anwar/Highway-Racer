#include "raylib.h"
#include <fstream>
#include <cmath>
using namespace std;

const int MAX_CRASH_SPARKS = 28; // max spark piece when two car hit

struct CrashSpark
{
    float x; // spark x spot
    float y; // spark y spot
    float vx; // spark side move speed
    float vy; // spark up-down move speed
    float life; // how much life spark left
    float maxLife; // start life time of spark
    float size; // spark box size
    Color color; // (red, green, blue, opacity)
};

struct DayCycleTheme
{
    Color terrainGreen; // grass side color (red, green, blue, opacity)
    Color shoulderColor; // road side edge color
    Color roadColor; // main road color
    Color railColor; // rail line color
    Color laneLineColor; // white lane stripe color
    float darknessOverlay; // how dark screen get (0 mean no dark, 1 mean full dark)
    float nightIntensity; // how much night time boost light bright (1 mean full night)
    bool lightsOn; // true = light glow turn on, false = light glow turn off
};

// blend one byte smooth from a to b
unsigned char LerpByte(unsigned char a, unsigned char b, float t)
{
    if (t < 0.0f) t = 0.0f; // clamp min 0
    if (t > 1.0f) t = 1.0f; // clamp max 1
    return (unsigned char)((float)a + ((float)b - (float)a) * t);
}

// blend full color smooth from a to b
Color LerpColorSmooth(Color a, Color b, float t)
{
    return Color{ // (red, green, blue, opacity)
        LerpByte(a.r, b.r, t),
        LerpByte(a.g, b.g, t),
        LerpByte(a.b, b.b, t),
        LerpByte(a.a, b.a, t)
    };
}

// blend float number smooth from a to b
float LerpFloatSmooth(float a, float b, float t)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return a + (b - a) * t;
}

// pick road color and time phase: normal day under 200 score, cycle every 200 after 200
DayCycleTheme GetDayCycleTheme(float score, int& outPhaseIndex)
{
    DayCycleTheme dayTheme = {
        { 52, 92, 62, 255 }, // (red, green, blue, opacity)
        { 68, 66, 76, 255 }, // (red, green, blue, opacity)
        { 28, 28, 36, 255 }, // (red, green, blue, opacity)
        { 175, 182, 194, 255 }, // (red, green, blue, opacity)
        Fade(RAYWHITE, 0.78f), // 78% opacity
        0.0f,
        0.0f,
        false // false = lights off in day
    };

    DayCycleTheme sunsetTheme = {
        { 64, 58, 52, 255 }, // (red, green, blue, opacity)
        { 92, 64, 62, 255 }, // (red, green, blue, opacity)
        { 36, 26, 38, 255 }, // (red, green, blue, opacity)
        { 225, 155, 110, 255 }, // (red, green, blue, opacity)
        Fade({ 255, 215, 150, 255 }, 0.80f), // { 255, 215, 150, 255 } = (red, green, blue, opacity); 80% opacity
        0.16f, // 16% dark tint
        0.0f,
        true // true = lights on at sunset
    };

    DayCycleTheme nightTheme = {
        { 16, 30, 24, 255 }, // (red, green, blue, opacity)
        { 28, 30, 40, 255 }, // (red, green, blue, opacity)
        { 12, 14, 22, 255 }, // (red, green, blue, opacity)
        { 110, 125, 148, 255 }, // (red, green, blue, opacity)
        Fade({ 190, 215, 255, 255 }, 0.75f), // { 190, 215, 255, 255 } = (red, green, blue, opacity); 75% opacity
        0.24f, // 24% dark tint
        1.0f, // full night boost
        true // true = lights on at night
    };

    if (score < 200.0f) {
        outPhaseIndex = 0; // stay day before score reach 200
        return dayTheme;
    }

    // after 200 score: 200 sunset, 400 night, 600 day, keep loop every 200 score
    float progressPast300 = score - 200.0f;
    const float phaseSpan = 200.0f; // 200 score each step
    int cycleStep = (int)(progressPast300 / phaseSpan);
    float blendT = (progressPast300 - (float)cycleStep * phaseSpan) / 50.0f; // smooth fade over 50 score
    if (blendT > 1.0f) blendT = 1.0f;

    int phasePattern[3] = { 1, 2, 0 }; // 1 = sunset, 2 = night, 0 = day
    int prevPhase = (cycleStep == 0) ? 0 : phasePattern[(cycleStep - 1) % 3]; // old time before switch
    int currPhase = phasePattern[cycleStep % 3]; // new time now
    outPhaseIndex = currPhase;

    DayCycleTheme themes[3] = { dayTheme, sunsetTheme, nightTheme };
    DayCycleTheme fromT = themes[prevPhase];
    DayCycleTheme toT = themes[currPhase];

    DayCycleTheme result;
    result.terrainGreen = LerpColorSmooth(fromT.terrainGreen, toT.terrainGreen, blendT);
    result.shoulderColor = LerpColorSmooth(fromT.shoulderColor, toT.shoulderColor, blendT);
    result.roadColor = LerpColorSmooth(fromT.roadColor, toT.roadColor, blendT);
    result.railColor = LerpColorSmooth(fromT.railColor, toT.railColor, blendT);
    result.laneLineColor = LerpColorSmooth(fromT.laneLineColor, toT.laneLineColor, blendT);
    result.darknessOverlay = LerpFloatSmooth(fromT.darknessOverlay, toT.darknessOverlay, blendT);
    result.nightIntensity = LerpFloatSmooth(fromT.nightIntensity, toT.nightIntensity, blendT);
    result.lightsOn = (currPhase != 0) || (blendT < 0.5f && prevPhase != 0); // true = not day or first half of fade back, false = full day
    return result;
}

// read old best score from file so not lost
int LoadBestScore(const char* filename)
{
    ifstream inFile(filename);
    int savedBest = 0;
    if (inFile.is_open()) // true = file opened ok, false = file missing or can't open
    {
        inFile >> savedBest;
        if (savedBest < 0) savedBest = 0; // clamp min 0
    }
    return savedBest;
}

// write new best score inside file for save
void SaveBestScore(const char* filename, int bestScore)
{
    ofstream outFile(filename);
    if (outFile.is_open()) // true = file ready to write, false = write failed
    {
        outFile << bestScore;
    }
}

void UpdateBestScore(int& bestScore, float score, const char* highScoreFile)
{
    if ((int)score > bestScore) { // true = new record beat old best score
        bestScore = (int)score;
        SaveBestScore(highScoreFile, bestScore);
    }
}

// check new enemy car and old enemy car so they not overlap spawn
bool IsSpawnSafe(int lane, float y, float height,
    int enemyLane[], float enemyY[], float carHeight[],
    int enemyType[], int currentIndex, int enemyCount)
{
    for (int j = 0; j < enemyCount; j++)
    {
        if (j == currentIndex) continue; // skip self car index
        if (enemyLane[j] == lane &&                     // is existing enemy and new enemy are in same lane
            y < enemyY[j] + carHeight[enemyType[j]] + 60 &&     // checking if there suddiciemt distance btw new enemy and existing enemy (60 is the minimum gap btw 2 cars)
            y + height + 60 > enemyY[j])
        {
            return false;                            // false = too close / overlap, not safe to spawn here
        }
    }
    return true;                                              // true = clear gap, safe to spawn here
}

void DrawCenteredButton(Rectangle btn, const char* label, int fontSize,
    Color fillColor, Color borderColor, Color textColor, Vector2 mousePos)
{
    bool hovered = CheckCollisionPointRec(mousePos, btn); // true = cursor over button, false = cursor outside
    Color currentFill = hovered ? Fade(ORANGE, 0.35f) : fillColor; // 35% orange hover tint
    Color currentBorder = hovered ? GOLD : borderColor;
    Color currentText = hovered ? RED : textColor;
    float borderThick = hovered ? 2.5f : 2.0f; // 2.5px hover border, 2px normal

    DrawRectangleRounded(btn, 0.25f, 8, currentFill);
    DrawRectangleRoundedLinesEx(btn, 0.25f, 8, borderThick, currentBorder);

    int textWidth = MeasureText(label, fontSize);
    DrawText(label, (int)(btn.x + (btn.width - textWidth) / 2.0f), // put text in middle of button x
        (int)(btn.y + (btn.height - fontSize) / 2.0f), fontSize, currentText); // put text in middle of button y
}

Texture2D LoadWhiteTransparentTexture(const char* filename)
{
    Image img = LoadImage(filename);
    if (img.data == nullptr) return Texture2D{ 0 }; // { 0 } = empty texture; if file not found then return empty texture

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageColorReplace(&img, WHITE, BLANK); // make white color go away transparent

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img); // free ram image after make texture

    if (tex.id != 0) SetTextureFilter(tex, TEXTURE_FILTER_POINT); // sharp pixel look if loaded (tex.id != 0 means valid gpu texture)
    return tex;
}

// draw wheel and side mirror on car body
void DrawVehicleWheelsAndMirrors(Rectangle bounds, bool hasMirrors, Color wheelColor, Color tireColor)
{
    float wheelW = 4.0f, wheelH = bounds.height * 0.16f; // 4px wide wheel, 16% height
    float frontY = bounds.y + bounds.height * 0.16f;
    float rearY = bounds.y + bounds.height * 0.68f;
    float ys[4] = { frontY, frontY, rearY, rearY };
    float xs[4] = { bounds.x - 2.0f, bounds.x + bounds.width - 2.0f,
                    bounds.x - 2.0f, bounds.x + bounds.width - 2.0f }; // 2px poke out left and right

    for (int i = 0; i < 4; i++) // loop all 4 wheels of car
    {
        DrawRectangle((int)xs[i], (int)ys[i], (int)wheelW, (int)wheelH, tireColor);
        DrawRectangle((int)(xs[i] + 1.0f), (int)(ys[i] + wheelH * 0.3f), 2, (int)(wheelH * 0.4f), wheelColor);
    }

    if (hasMirrors) // true = draw side mirrors, false = no side mirrors
    {
        float mirrorY = bounds.y + bounds.height * 0.34f;
        DrawRectangle((int)(bounds.x - 3.0f), (int)mirrorY, 3, 4, wheelColor); // 3px x 4px mirror
        DrawRectangle((int)(bounds.x + bounds.width), (int)mirrorY, 3, 4, wheelColor); // 3px x 4px mirror
    }
}

// draw car glass and roof top for sedan and taxi
void DrawCabinAndGlass(Rectangle bounds, Color roofColor, Color glassBase, Color glassShine)
{
    Rectangle rearGlass = { bounds.x + 6.0f, bounds.y + bounds.height * 0.16f, bounds.width - 12.0f, bounds.height * 0.13f }; // (x, y, width, height)
    Rectangle roof = { bounds.x + 6.0f, bounds.y + bounds.height * 0.31f, bounds.width - 12.0f, bounds.height * 0.28f }; // (x, y, width, height)
    Rectangle frontGlass = { bounds.x + 5.0f, bounds.y + bounds.height * 0.61f, bounds.width - 10.0f, bounds.height * 0.15f }; // (x, y, width, height)

    DrawRectangleRounded(rearGlass, 0.2f, 4, glassBase);
    DrawRectangleRounded(roof, 0.2f, 4, roofColor);
    DrawRectangleRounded(frontGlass, 0.2f, 4, glassBase);
    DrawLine((int)(frontGlass.x + 3.0f), (int)(frontGlass.y + 2.0f),
        (int)(frontGlass.x + 8.0f), (int)(frontGlass.y + frontGlass.height - 2.0f), Fade(glassShine, 0.65f)); // glass shine line at 65% opacity
}

// pick color for player car: 0 = Red, 1 = Green, 2 = Blue
void GetPlayerCarColors(int selectedCar, Color& bodyMain, Color& bodyShadow)
{
    if (selectedCar == 1) // green car color
    {
        bodyMain = { 35, 185, 75, 255 }; // (red, green, blue, opacity)
        bodyShadow = { 18, 105, 42, 255 }; // (red, green, blue, opacity)
    }
    else if (selectedCar == 2) // blue car color
    {
        bodyMain = { 45, 120, 225, 255 }; // (red, green, blue, opacity)
        bodyShadow = { 22, 65, 135, 255 }; // (red, green, blue, opacity)
    }
    else // 0 = red car color default
    {
        bodyMain = { 215, 35, 45, 255 }; // (red, green, blue, opacity)
        bodyShadow = { 130, 18, 26, 255 }; // (red, green, blue, opacity)
    }
}

// draw backup player car if png not found
void DrawSubstitutePlayerCar(Rectangle bounds, int selectedCar = 0)
{
    Color bodyMain, bodyShadow;
    GetPlayerCarColors(selectedCar, bodyMain, bodyShadow); // get chosen car color
    Color glassBase = { 28, 38, 56, 255 }, glassShine = { 95, 135, 175, 255 }, tireColor = { 18, 18, 22, 255 }; // each color is (red, green, blue, opacity)

    DrawRectangleRounded({ bounds.x + 2.0f, bounds.y + 4.0f, bounds.width, bounds.height }, 0.25f, 8, Fade(BLACK, 0.35f)); // { x, y, width, height }; 2px x, 4px y shadow at 35% opacity
    DrawVehicleWheelsAndMirrors(bounds, true, LIGHTGRAY, tireColor); // true = include side mirrors
    DrawRectangleRounded(bounds, 0.25f, 8, bodyMain);
    DrawRectangleRoundedLinesEx(bounds, 0.25f, 8, 1.5f, bodyShadow); // 1.5px edge line

    // two white racing line on hood and roof
    float stripeX1 = bounds.x + bounds.width * 0.5f - 5.0f;
    float stripeX2 = bounds.x + bounds.width * 0.5f + 2.0f;
    DrawRectangle((int)stripeX1, (int)(bounds.y + 3.0f), 3, (int)(bounds.height - 6.0f), Fade(WHITE, 0.75f)); // 3px stripe at 75% opacity
    DrawRectangle((int)stripeX2, (int)(bounds.y + 3.0f), 3, (int)(bounds.height - 6.0f), Fade(WHITE, 0.75f));

    // front glass, roof, and back glass
    Rectangle frontGlass = { bounds.x + 5.0f, bounds.y + bounds.height * 0.24f, bounds.width - 10.0f, bounds.height * 0.14f }; // (x, y, width, height)
    Rectangle roof = { bounds.x + 6.0f, bounds.y + bounds.height * 0.38f, bounds.width - 12.0f, bounds.height * 0.27f }; // (x, y, width, height)
    Rectangle rearGlass = { bounds.x + 6.0f, bounds.y + bounds.height * 0.65f, bounds.width - 12.0f, bounds.height * 0.12f }; // (x, y, width, height)

    DrawRectangleRounded(frontGlass, 0.2f, 6, glassBase);
    DrawLine((int)(frontGlass.x + 3.0f), (int)(frontGlass.y + 3.0f),
        (int)(frontGlass.x + 9.0f), (int)(frontGlass.y + frontGlass.height - 3.0f), Fade(glassShine, 0.7f));
    DrawRectangleRounded(roof, 0.22f, 6, bodyShadow);
    DrawRectangleRoundedLinesEx(roof, 0.22f, 6, 1.0f, Fade(bodyMain, 0.7f));
    DrawRectangleRounded(rearGlass, 0.2f, 6, glassBase);

    // front light and back red light
    DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + 2.0f), 7, 3, { 255, 245, 160, 255 }); // (red, green, blue, opacity)
    DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + 2.0f), 7, 3, { 255, 245, 160, 255 }); // (red, green, blue, opacity)
    DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + bounds.height - 4.0f), bounds.width - 8.0f, 3, { 255, 50, 50, 255 }); // (red, green, blue, opacity)
}

// draw backup enemy car if image not loaded
// typeIdx: 0 = Taxi, 1 = Van, 2 = Truck, 3 = Normal Car
void DrawSubstituteEnemyVehicle(Rectangle bounds, int typeIdx, Color fallbackColor)
{
    Color glassBase = { 26, 34, 48, 255 }, glassShine = { 90, 125, 160, 255 }, tireColor = { 18, 18, 22, 255 }; // each color is (red, green, blue, opacity)
    Color headlightCol = { 255, 245, 160, 255 }; // warm yellow front lamp (red, green, blue, opacity)

    DrawRectangleRounded({ bounds.x + 2.0f, bounds.y + 4.0f, bounds.width, bounds.height }, 0.2f, 6, Fade(BLACK, 0.35f)); // { x, y, width, height }

    if (typeIdx == 0) // Taxi
    {
        Color taxiBody = { 245, 195, 20, 255 }, taxiDark = { 180, 130, 10, 255 }; // each color is (red, green, blue, opacity)
        DrawVehicleWheelsAndMirrors(bounds, true, GRAY, tireColor); // true = include side mirrors
        DrawRectangleRounded(bounds, 0.22f, 6, taxiBody);
        DrawRectangleRoundedLinesEx(bounds, 0.22f, 6, 1.5f, taxiDark);

        // black box pattern on taxi side (3px squares)
        int bandY = (int)(bounds.y + bounds.height * 0.46f);
        for (int cx = (int)(bounds.x + 3.0f); cx < (int)(bounds.x + bounds.width - 5.0f); cx += 6)
        {
            DrawRectangle(cx, bandY, 3, 3, { 30, 30, 35, 255 }); // (red, green, blue, opacity)
            DrawRectangle(cx + 3, bandY + 3, 3, 3, { 30, 30, 35, 255 }); // (red, green, blue, opacity)
        }

        DrawCabinAndGlass(bounds, taxiDark, glassBase, glassShine);

        // white taxi sign on top (14px x 6px)
        Rectangle sign = { bounds.x + bounds.width * 0.5f - 7.0f, bounds.y + bounds.height * 0.42f, 14.0f, 6.0f }; // (x, y, width, height)
        DrawRectangleRounded(sign, 0.3f, 4, WHITE);
        DrawRectangleRoundedLinesEx(sign, 0.3f, 4, 1.0f, BLACK);

        // front light and back red light
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + bounds.height - 4.0f), 7, 3, headlightCol);
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + bounds.height - 4.0f), 7, 3, headlightCol);
        DrawRectangle((int)(bounds.x + 5.0f), (int)(bounds.y + 2.0f), 6, 2, RED);
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + 2.0f), 6, 2, RED);
    }
    else if (typeIdx == 1) // Van
    {
        Color vanBody = { 70, 145, 215, 255 }, vanRoof = { 195, 215, 235, 255 }, vanEdge = { 35, 75, 125, 255 }; // each color is (red, green, blue, opacity)
        DrawVehicleWheelsAndMirrors(bounds, true, LIGHTGRAY, tireColor); // true = include side mirrors
        DrawRectangleRounded(bounds, 0.18f, 6, vanBody);
        DrawRectangleRoundedLinesEx(bounds, 0.18f, 6, 1.5f, vanEdge);

        Rectangle rearGlass = { bounds.x + 6.0f, bounds.y + bounds.height * 0.09f, bounds.width - 12.0f, bounds.height * 0.10f }; // (x, y, width, height)
        Rectangle roof = { bounds.x + 5.0f, bounds.y + bounds.height * 0.21f, bounds.width - 10.0f, bounds.height * 0.45f }; // (x, y, width, height)
        Rectangle frontGlass = { bounds.x + 5.0f, bounds.y + bounds.height * 0.68f, bounds.width - 10.0f, bounds.height * 0.16f }; // (x, y, width, height)

        DrawRectangleRounded(rearGlass, 0.15f, 4, glassBase);
        DrawRectangleRounded(roof, 0.18f, 6, vanRoof);
        DrawRectangleRoundedLinesEx(roof, 0.18f, 6, 1.0f, vanEdge);

        // roof rack line on van
        DrawLine((int)(roof.x + 3.0f), (int)(roof.y + roof.height * 0.35f), (int)(roof.x + roof.width - 3.0f), (int)(roof.y + roof.height * 0.35f), vanEdge);
        DrawLine((int)(roof.x + 3.0f), (int)(roof.y + roof.height * 0.70f), (int)(roof.x + roof.width - 3.0f), (int)(roof.y + roof.height * 0.70f), vanEdge);

        DrawRectangleRounded(frontGlass, 0.15f, 4, glassBase);
        DrawLine((int)(frontGlass.x + 3.0f), (int)(frontGlass.y + 2.0f),
            (int)(frontGlass.x + 9.0f), (int)(frontGlass.y + frontGlass.height - 2.0f), Fade(glassShine, 0.65f));
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + bounds.height - 4.0f), 8, 3, headlightCol);
        DrawRectangle((int)(bounds.x + bounds.width - 12.0f), (int)(bounds.y + bounds.height - 4.0f), 8, 3, headlightCol);
        // back red light on van
        DrawRectangle((int)(bounds.x + 5.0f), (int)(bounds.y + 2.0f), 6, 2, RED);
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + 2.0f), 6, 2, RED);
    }
    else if (typeIdx == 2) // Truck (Semi / Cargo Truck)
    {
        Color trailerBase = { 225, 230, 238, 255 }, trailerBorder = { 120, 130, 145, 255 }; // each color is (red, green, blue, opacity)
        Color cabBase = { 45, 135, 85, 255 }, cabBorder = { 20, 65, 40, 255 }; // each color is (red, green, blue, opacity)
        float cabH = bounds.height * 0.27f, trailerH = bounds.height - cabH - 3.0f; // 27% front cab height, 3px gap

        // back container wheel and front cab wheel
        DrawRectangle((int)(bounds.x - 2.0f), (int)(bounds.y + trailerH * 0.65f), 4, 11, tireColor); // 4px x 11px rear tire
        DrawRectangle((int)(bounds.x + bounds.width - 2.0f), (int)(bounds.y + trailerH * 0.65f), 4, 11, tireColor);
        DrawRectangle((int)(bounds.x - 2.0f), (int)(bounds.y + trailerH + cabH * 0.35f), 4, 10, tireColor); // 4px x 10px front tire
        DrawRectangle((int)(bounds.x + bounds.width - 2.0f), (int)(bounds.y + trailerH + cabH * 0.35f), 4, 10, tireColor);

        // container box and cross line
        Rectangle trailer = { bounds.x + 2.0f, bounds.y + 1.0f, bounds.width - 4.0f, trailerH }; // (x, y, width, height)
        DrawRectangleRounded(trailer, 0.1f, 4, trailerBase);
        DrawRectangleRoundedLinesEx(trailer, 0.1f, 4, 1.5f, trailerBorder);
        for (float ry = trailer.y + 10.0f; ry < trailer.y + trailer.height - 6.0f; ry += 12.0f) // ribs every 12px down trailer
            DrawLine((int)(trailer.x + 3.0f), (int)ry, (int)(trailer.x + trailer.width - 3.0f), (int)ry, Fade(trailerBorder, 0.65f));

        // front truck cabin, glass, mirror, and headlight
        Rectangle cab = { bounds.x + 3.0f, bounds.y + trailerH + 2.0f, bounds.width - 6.0f, cabH }; // (x, y, width, height)
        DrawRectangleRounded(cab, 0.15f, 4, cabBase);
        DrawRectangleRoundedLinesEx(cab, 0.15f, 4, 1.5f, cabBorder);
        DrawRectangleRounded({ cab.x + 4.0f, cab.y + cab.height * 0.55f, cab.width - 8.0f, 6.0f }, 0.2f, 4, glassBase); // { x, y, width, height }
        DrawRectangle((int)(cab.x - 3.0f), (int)(cab.y + cab.height * 0.45f), 3, 4, LIGHTGRAY);
        DrawRectangle((int)(cab.x + cab.width), (int)(cab.y + cab.height * 0.45f), 3, 4, LIGHTGRAY);
        DrawRectangle((int)(cab.x + 3.0f), (int)(bounds.y + bounds.height - 4.0f), 8, 3, headlightCol);
        DrawRectangle((int)(cab.x + cab.width - 11.0f), (int)(bounds.y + bounds.height - 4.0f), 8, 3, headlightCol);
        // back red light on truck
        DrawRectangle((int)(trailer.x + 3.0f), (int)(trailer.y + 1.0f), 6, 3, RED);
        DrawRectangle((int)(trailer.x + trailer.width - 9.0f), (int)(trailer.y + 1.0f), 6, 3, RED);
    }
    else // 3 = Normal Car (Sedan / Hatchback)
    {
        Color carDark = { (unsigned char)(fallbackColor.r * 0.65f), // 65% shade for trim; (red, green, blue, opacity)
                         (unsigned char)(fallbackColor.g * 0.65f),
                         (unsigned char)(fallbackColor.b * 0.65f), 255 };
        DrawVehicleWheelsAndMirrors(bounds, true, LIGHTGRAY, tireColor); // true = include side mirrors
        DrawRectangleRounded(bounds, 0.22f, 6, fallbackColor);
        DrawRectangleRoundedLinesEx(bounds, 0.22f, 6, 1.5f, carDark);
        DrawCabinAndGlass(bounds, carDark, glassBase, glassShine);
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + bounds.height - 4.0f), 7, 3, headlightCol);
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + bounds.height - 4.0f), 7, 3, headlightCol);
        // back red light on normal car
        DrawRectangle((int)(bounds.x + 5.0f), (int)(bounds.y + 2.0f), 6, 2, RED);
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + 2.0f), 6, 2, RED);
    }
}

// draw front light big + bright more at night
void DrawFrontHeadlightGlow(Rectangle bounds, bool facingDown, bool lightsOn, float nightIntensity)
{
    if (!lightsOn) return; // false = lights off in day time, skip glow

    float n = nightIntensity;
    if (n < 0.0f) n = 0.0f; // clamp min 0
    if (n > 1.0f) n = 1.0f; // clamp max 1

    // front light big and bright more when night come
    float headRadius = 9.0f + 5.0f * n; // 9px up to 14px glow radius
    float headCoreAlpha = 0.34f + 0.36f * n; // 34% up to 70% glow alpha
    float headBeamAlpha = 0.20f + 0.24f * n; // 20% up to 44% beam alpha
    Color headRadiusColor = LerpColorSmooth(Color{ 255, 235, 155, 255 }, Color{ 255, 255, 238, 255 }, n); // bright warm white front glow; each color is (red, green, blue, opacity)
    Color headBeamColor = LerpColorSmooth(Color{ 255, 240, 170, 255 }, Color{ 255, 255, 242, 255 }, n); // bright front beam light; each color is (red, green, blue, opacity)

    if (facingDown) { // true = enemy car facing down toward player, false = player car facing up
        // other car front light shine down with big glow and bright color
        float ly = bounds.y + bounds.height - 3.0f; // front edge y when car face down
        float beamLen = 28.0f + 10.0f * n; // 28px up to 38px beam length
        DrawCircle((int)(bounds.x + 7.0f), (int)ly, headRadius, Fade(headRadiusColor, headCoreAlpha));
        DrawCircle((int)(bounds.x + bounds.width - 7.0f), (int)ly, headRadius, Fade(headRadiusColor, headCoreAlpha));
        DrawTriangle({ bounds.x + 4.0f, ly }, { bounds.x - 4.0f, ly + beamLen }, { bounds.x + 12.0f, ly + beamLen }, // each point is (x, y)
            Fade(headBeamColor, headBeamAlpha));
        DrawTriangle({ bounds.x + bounds.width - 4.0f, ly }, { bounds.x + bounds.width - 12.0f, ly + beamLen }, // each point is (x, y)
            { bounds.x + bounds.width + 4.0f, ly + beamLen }, Fade(headBeamColor, headBeamAlpha));
    }
    else {
        // player car front beam up with big glow and bright color
        float fy = bounds.y + 2.0f; // front edge y when car face up
        float beamLen = 38.0f + 12.0f * n; // 38px up to 50px beam length
        DrawCircle((int)(bounds.x + 7.0f), (int)fy, headRadius, Fade(headRadiusColor, headCoreAlpha + 0.05f)); // +5% extra glow on player car
        DrawCircle((int)(bounds.x + bounds.width - 7.0f), (int)fy, headRadius, Fade(headRadiusColor, headCoreAlpha + 0.05f));
        DrawTriangle({ bounds.x + 7.0f, fy }, { bounds.x - 5.0f, fy - beamLen }, { bounds.x + 15.0f, fy - beamLen }, // each point is (x, y); +3% extra beam on player car
            Fade(headBeamColor, headBeamAlpha + 0.03f));
        DrawTriangle({ bounds.x + bounds.width - 7.0f, fy }, { bounds.x + bounds.width - 15.0f, fy - beamLen }, // each point is (x, y)
            { bounds.x + bounds.width + 5.0f, fy - beamLen }, Fade(headBeamColor, headBeamAlpha + 0.03f));
    }
}

// draw bright front lamp + neon red back light
void DrawCarBrightLampsAboveTint(Rectangle bounds, bool facingDown, bool lightsOn, float nightIntensity)
{
    if (!lightsOn) return; // false = lights off in day time, skip

    float n = nightIntensity;
    if (n < 0.0f) n = 0.0f; // clamp min 0
    if (n > 1.0f) n = 1.0f; // clamp max 1

    // front lamp get a little brighter when night come
    float frontLightAlpha = 0.65f + 0.35f * n; // 65% up to 100% alpha
    Color frontLampColor = LerpColorSmooth(Color{ 255, 245, 175, 255 }, Color{ 255, 255, 235, 255 }, n); // bright front lamp at night; each color is (red, green, blue, opacity)

    // back light turn neon red bright more at night
    float backLightAlpha = 0.65f + 0.35f * n; // 65% up to 100% alpha
    Color neonRed = LerpColorSmooth(Color{ 255, 10, 45, 255 }, Color{ 255, 0, 55, 255 }, n); // bright neon red at night; each color is (red, green, blue, opacity)

    if (facingDown) { // true = car facing down, false = car facing up
        // other car front lamp on bottom edge get brighter at night
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + bounds.height - 4.0f), 7, 3, Fade(frontLampColor, frontLightAlpha)); // 7px x 3px
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + bounds.height - 4.0f), 7, 3, Fade(frontLampColor, frontLightAlpha));

        // other car back light on top edge get neon red bright
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + 1.0f), 7, 3, Fade(neonRed, backLightAlpha)); // 7px x 3px
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + 1.0f), 7, 3, Fade(neonRed, backLightAlpha));
    }
    else {
        // player car front lamp on top edge get brighter at night
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + 2.0f), 7, 3, Fade(frontLampColor, frontLightAlpha)); // 7px x 3px
        DrawRectangle((int)(bounds.x + bounds.width - 11.0f), (int)(bounds.y + 2.0f), 7, 3, Fade(frontLampColor, frontLightAlpha));

        // player car back light on bottom edge get neon red bright
        DrawRectangle((int)(bounds.x + 4.0f), (int)(bounds.y + bounds.height - 4.0f), bounds.width - 8.0f, 3,
            Fade(neonRed, backLightAlpha)); // 3px tall rear bar
    }
}

// draw green side, rail pole, and moving road using day cycle color
void DrawEnhancedRoadAndSidelines(int screenWidth, int screenHeight, float verticalmove, const DayCycleTheme& theme)
{
    Color terrainGreen = theme.terrainGreen; // grass color from day cycle
    Color shoulderColor = theme.shoulderColor; // shoulder color from day cycle
    Color roadColor = theme.roadColor; // road color from day cycle

    // 1. Sideline green base (0..150 left, 650..end right)
    DrawRectangle(0, 0, 150, screenHeight, terrainGreen);
    DrawRectangle(650, 0, screenWidth - 650, screenHeight, terrainGreen);

    float tileStep = 70.0f; // 70px step between road/rail tiles
    int stepIndex = 0;
    for (float y = -tileStep + verticalmove; y < screenHeight + tileStep; y += tileStep, stepIndex++)
    {
        int iy = (int)y;

        // rail pole (6px x 10px) and yellow shine every two pole
        DrawRectangle(136, iy + 12, 6, 10, { 130, 136, 148, 255 }); // (red, green, blue, opacity)
        DrawRectangle(658, iy + 12, 6, 10, { 130, 136, 148, 255 }); // (red, green, blue, opacity)
        if (stepIndex % 2 == 0) // true = every second post get yellow shine (2px x 4px)
        {
            DrawRectangle(138, iy + 14, 2, 4, { 255, 215, 90, 255 }); // (red, green, blue, opacity)
            DrawRectangle(660, iy + 14, 2, 4, { 255, 215, 90, 255 }); // (red, green, blue, opacity)
        }
    }

    // straight rail line, side border, and dark shade
    DrawRectangle(138, 0, 3, screenHeight, theme.railColor); // 3px rail
    DrawRectangle(138, 0, 3, 1, { 225, 232, 242, 255 }); // (red, green, blue, opacity); 1px top highlight
    DrawRectangle(659, 0, 3, screenHeight, theme.railColor);
    DrawRectangle(142, 0, 8, screenHeight, shoulderColor); // 8px shoulder
    DrawRectangle(650, 0, 8, screenHeight, shoulderColor);
    DrawRectangle(141, 0, 2, screenHeight, Fade(BLACK, 0.25f)); // 2px shadow at 25% opacity
    DrawRectangle(657, 0, 2, screenHeight, Fade(BLACK, 0.25f));

    // dark road (500px wide from x=150) and small dot so look moving
    DrawRectangle(150, 0, 500, screenHeight, roadColor);
    int speckleXs[5] = { 175, 270, 385, 490, 595 }, speckleYs[5] = { 8, 26, 15, 44, 20 }, speckleHs[5] = { 5, 4, 6, 4, 5 }; // tiny road dot spots and heights (px)
    for (float y = -tileStep + verticalmove; y < screenHeight + tileStep; y += tileStep)
    {
        for (int s = 0; s < 5; s++) // draw tiny road dots so road look moving
            DrawRectangle(speckleXs[s], (int)y + speckleYs[s], 2, speckleHs[s], Fade(WHITE, 0.05f)); // 5% opacity dot
    }

    // road edge line and moving lane line
    DrawRectangle(150, 0, 4, screenHeight, theme.laneLineColor); // 4px edge line
    DrawRectangle(646, 0, 4, screenHeight, theme.laneLineColor);
    // y is the vertical position of white zebra line (vertical screen is 450)
    for (float y = -55.0f + verticalmove; y < screenHeight; y += 70.0f)
    {
        for (int lx = 248; lx <= 548; lx += 100) // draw white line (4px x 30px) every 100px for each lane gap
            DrawRectangle(lx, (int)y, 4, 30, theme.laneLineColor);
    }
}

// clear old spark and flash state when round start
void ResetCrashEffects(bool& crashActive, float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    float& impactX, float& impactY, CrashSpark sparks[])
{
    crashActive = false; // false = no crash effect active right now
    hitStopTimer = 0.0f; // reset hit-stop timer
    crashTransitionDelay = 0.0f; // reset game over wait timer
    shakeTimer = 0.0f; // reset shake timer
    shakeMagnitude = 0.0f; // reset shake power
    flashTimer = 0.0f; // reset flash timer
    impactX = 0.0f;
    impactY = 0.0f;
    for (int i = 0; i < MAX_CRASH_SPARKS; i++)
        sparks[i].life = 0.0f; // turn off all spark
}

// spawn spark burst and start shake + hit-stop right at hit spot
void TriggerCrashImpact(float x, float y, bool& crashActive,
    float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    float& impactX, float& impactY, CrashSpark sparks[])
{
    crashActive = true; // true = crash effect running
    hitStopTimer = 0.09f; // brief 0.09s freeze frame so hit feel punchy
    crashTransitionDelay = 0.55f; // wait 0.55s before game over screen show
    shakeTimer = 0.42f; // 0.42s screen shake time
    shakeMagnitude = 11.0f; // 11px strong shake at start
    flashTimer = 0.14f; // 0.14s bright flash at hit spot
    impactX = x; // save hit x
    impactY = y; // save hit y

    Color sparkPalette[4] = { WHITE, YELLOW, ORANGE, RED }; // spark color list
    for (int i = 0; i < MAX_CRASH_SPARKS; i++)
    {
        float angle = (float)GetRandomValue(0, 359) * DEG2RAD; // random fly angle (0..359 deg)
        float speed = (float)GetRandomValue(75, 260); // random fly speed (75..260 px/s)
        sparks[i].x = x;
        sparks[i].y = y;
        sparks[i].vx = cosf(angle) * speed;
        sparks[i].vy = sinf(angle) * speed - 35.0f; // little upward pop (-35 px/s)
        sparks[i].maxLife = (float)GetRandomValue(22, 45) / 100.0f; // 0.22s..0.45s life
        sparks[i].life = sparks[i].maxLife;
        sparks[i].size = (float)GetRandomValue(3, 6); // 3px..6px spark box
        sparks[i].color = sparkPalette[i % 4];
    }
}

// move spark, fade flash, and count shake + hit-stop + game over delay
void UpdateCrashEffects(int& screen, float& gameOverButtonDelay,
    bool& crashActive, float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    CrashSpark sparks[], float dt)
{
    if (!crashActive) return; // false = nothing to update when no crash

    if (hitStopTimer > 0.0f) {
        hitStopTimer -= dt; // hold frame quick for hit punch
        if (hitStopTimer < 0.0f) hitStopTimer = 0.0f;
        return; // pause spark move for tiny hit-stop beat
    }

    if (shakeTimer > 0.0f) {
        shakeTimer -= dt; // count down shake
        if (shakeTimer < 0.0f) shakeTimer = 0.0f;
    }

    if (flashTimer > 0.0f) {
        flashTimer -= dt; // count down flash
        if (flashTimer < 0.0f) flashTimer = 0.0f;
    }

    for (int i = 0; i < MAX_CRASH_SPARKS; i++) {
        if (sparks[i].life > 0.0f) { // true = spark still alive
            sparks[i].x += sparks[i].vx * dt; // move spark x
            sparks[i].y += sparks[i].vy * dt; // move spark y
            sparks[i].vy += 420.0f * dt; // pull spark down (420 px/s^2)
            sparks[i].life -= dt; // shrink spark life
            if (sparks[i].life < 0.0f) sparks[i].life = 0.0f;
        }
    }

    if (crashTransitionDelay > 0.0f) {
        crashTransitionDelay -= dt; // count down before go screen 4
        if (crashTransitionDelay <= 0.0f) {
            crashTransitionDelay = 0.0f;
            gameOverButtonDelay = 1.2f; // 1.2s button delay on game over screen
            screen = 4; // move to game over screen
        }
    }
}

// draw impact flash and flying spark at hit point
void DrawCrashFlashAndSparks(bool crashActive, float flashTimer, float impactX, float impactY, CrashSpark sparks[])
{
    if (!crashActive) return; // false = don't draw crash flash/sparks

    if (flashTimer > 0.0f) {
        float flashRatio = flashTimer / 0.14f; // fade flash smooth
        DrawCircle((int)impactX, (int)impactY, 34.0f * flashRatio + 8.0f, Fade(YELLOW, 0.55f * flashRatio)); // outer yellow glow (up to 42px, 55% opacity)
        DrawCircle((int)impactX, (int)impactY, 18.0f * flashRatio + 4.0f, Fade(WHITE, 0.90f * flashRatio)); // bright white center (up to 22px, 90% opacity)
    }

    for (int i = 0; i < MAX_CRASH_SPARKS; i++) {
        if (sparks[i].life > 0.0f) { // true = draw active spark
            float alphaRatio = sparks[i].life / sparks[i].maxLife;
            float sz = sparks[i].size * alphaRatio + 1.0f; // keep at least 1px while fading out
            DrawRectangle((int)(sparks[i].x - sz * 0.5f), (int)(sparks[i].y - sz * 0.5f),
                (int)sz, (int)sz, Fade(sparks[i].color, alphaRatio)); // draw spark bit
        }
    }
}

void SpawnEnemies(int enemyLane[], int enemyType[], float enemyY[],
    float carHeight[], int enemyTypeCount, int enemyCount, bool initialSpawn)
{
    for (int i = 0; i < enemyCount; i++)
    {
        enemyLane[i] = GetRandomValue(0, 4);                  // decide lane (0..4)
        enemyType[i] = GetRandomValue(0, enemyTypeCount - 1);                 // decide type (0..3)
        enemyY[i] = initialSpawn ? (-100 - i * 180 - GetRandomValue(0, 100)) // true = initial round start spawn above screen
            : (-carHeight[enemyType[i]] - GetRandomValue(100, 300)); // false = respawn 100..300px above screen

        while (!IsSpawnSafe(enemyLane[i], enemyY[i], carHeight[enemyType[i]],
            enemyLane, enemyY, carHeight, enemyType, i, enemyCount))
        {
            enemyY[i] -= 150;                  // sub 150 when dist btw 2 cars is less than 60 . when spawn is not safe so it will make it safe.
        }
    }
}

// reset player, speed, score, timer, and enemy car when round start again
void ResetGameRound(int& playerLane, float& roadSpeed, float& score,
    float& verticalmove, float& countdown, float& trafficDelay, float& musicDelay, bool& isPaused,
    bool& crashActive, float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    float& impactX, float& impactY, CrashSpark sparks[],
    int enemyLane[], int enemyType[], float enemyY[], float carHeight[],
    int enemyTypeCount, int enemyCount)
{
    playerLane = 2; // put player back middle lane
    roadSpeed = 150.0f; // reset speed to 150 px/s normal start speed
    score = 0.0f;
    verticalmove = 0.0f;
    countdown = 3.0f; // f means it is in float not in decimal (3s countdown)
    trafficDelay = 1.0f; // wait 1 second after GO! before traffic starts
    musicDelay = 0.1f; // wait 0.1 second after GO! before gameplay music starts
    isPaused = false; // false = unpaused at start of round
    ResetCrashEffects(crashActive, hitStopTimer, crashTransitionDelay, shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks); // clear crash effect
    SpawnEnemies(enemyLane, enemyType, enemyY, carHeight, enemyTypeCount, enemyCount, true); // true = initial start layout
}

// play or stop one music loop cleanly
void SyncMusicStream(Music& track, bool shouldPlay, float volume)
{
    if (track.stream.buffer == nullptr) return;

    track.looping = true; // keep track looping
    SetMusicVolume(track, volume); // 0.0 mute to 1.0 full

    if (shouldPlay) { // true = play and keep buffer fed, false = stop track
        if (!IsMusicStreamPlaying(track)) PlayMusicStream(track);
        UpdateMusicStream(track); // feed audio buffer every frame
    }
    else {
        if (IsMusicStreamPlaying(track)) StopMusicStream(track);
    }
}

// play menu music on menu and play game music 3s after GO! start
void UpdateScreenMusic(int screen, bool soundOn, bool isPaused, bool crashActive, float countdown, float musicDelay,
    Music& menuMusic, Music& gameMusic)
{
    float vol = soundOn ? 0.6f : 0.0f; // 60% volume when soundOn is true, 0% when false
    bool playGameMusic = (screen == 2 && !isPaused && !crashActive && countdown == 0 && musicDelay <= 0.0f); // true = active driving after 3s delay, false = pause/crash/countdown/menu

    SyncMusicStream(menuMusic, screen == 1 || screen == 5, vol); // true on menu (1) and car select (5)
    SyncMusicStream(gameMusic, playGameMusic, vol); // play driving music 3s after GO! when not pause
}

// play sound effect if sound on and file load ok
void PlaySoundEffect(Sound& sfx, bool soundOn)
{
    if (soundOn && sfx.frameCount > 0) PlaySound(sfx); // true when soundOn is true and sound loaded
}

// intro screen logic
void UpdateIntroScreen(int& screen, float& alpha, float& transition, float dt)
{
    alpha += 200 * dt; // fade in at 200/s
    if (alpha > 255) alpha = 255; // Max range is 255
    if (alpha >= 255) transition += 2.0f * dt; // start black fade at 2.0/s after text full show
    if (transition >= 1) { transition = 1; screen = 1; } // max tranistion is 1
}

// menu screen button click logic
void UpdateMenuScreen(int& screen, bool& shouldExit, Vector2 mouse,
    Rectangle start, Rectangle setting, Rectangle exit,
    bool soundOn, Sound& buttonClickSfx)
{
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { // true = left mouse button clicked this frame
        if (CheckCollisionPointRec(mouse, start)) { // true = cursor over start button
            PlaySoundEffect(buttonClickSfx, soundOn);
            screen = 5; // go selection screen when click start
        }
        else if (CheckCollisionPointRec(mouse, setting)) { // true = cursor over setting button
            PlaySoundEffect(buttonClickSfx, soundOn);
            screen = 3;
        }
        else if (CheckCollisionPointRec(mouse, exit)) shouldExit = true; // true = quit game loop
    }
}

// selection screen click car and top start button logic
void UpdateSelectionScreen(int& screen, int& selectedCar, Vector2 mouse,
    Rectangle topStartButton, Rectangle carCards[], int carOptionCount,
    bool soundOn, Sound& buttonClickSfx,
    int& playerLane, float& roadSpeed, float& score, float& verticalmove,
    float& countdown, float& trafficDelay, float& musicDelay, bool& isPaused,
    bool& crashActive, float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    float& impactX, float& impactY, CrashSpark sparks[],
    int enemyLane[], int enemyType[], float enemyY[], float carHeight[],
    int enemyTypeCount, int enemyCount)
{
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { // true = left mouse button clicked on selection screen
        for (int i = 0; i < carOptionCount; i++) { // check all 3 car box
            if (CheckCollisionPointRec(mouse, carCards[i])) { // true = clicked inside car card i
                selectedCar = i; // save pick car (0 red, 1 green, 2 blue)
                PlaySoundEffect(buttonClickSfx, soundOn);
                break;
            }
        }

        if (CheckCollisionPointRec(mouse, topStartButton)) { // true = clicked start button at top
            PlaySoundEffect(buttonClickSfx, soundOn);
            ResetGameRound(playerLane, roadSpeed, score, verticalmove, countdown,
                trafficDelay, musicDelay, isPaused, crashActive, hitStopTimer, crashTransitionDelay,
                shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks,
                enemyLane, enemyType, enemyY, carHeight, enemyTypeCount, enemyCount);
            screen = 2; // start game now
        }
    }
}

// gameplay screen move, pause, timer, enemy car, and crash check
void UpdateGameplayScreen(int& screen, bool& shouldExit, bool& isPaused,
    bool& crashActive, float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    float& impactX, float& impactY, CrashSpark sparks[],
    int& playerLane, float& roadSpeed, float& score,
    int& bestScore, const char* highScoreFile, float& verticalmove,
    float& countdown, float& trafficDelay, float& musicDelay, float& gameOverButtonDelay,
    bool soundOn, Sound& crashSfx,
    int enemyLane[], int enemyType[], float enemyY[],
    float carWidth[], float carHeight[], int enemyTypeCount, int enemyCount, float dt)
{
    if (crashActive) { // true = currently playing crash shake/sparks/hit-stop
        UpdateCrashEffects(screen, gameOverButtonDelay, crashActive, hitStopTimer,
            crashTransitionDelay, shakeTimer, shakeMagnitude, flashTimer, sparks, dt);
        return;
    }

    if (!isPaused) { // true = game is running normally
        if (IsKeyPressed(KEY_ESCAPE)) { // press escape one time to pause
            isPaused = true; // true = pause game
            return;
        }
    }
    else { // isPaused is true = game is paused
        if (IsKeyPressed(KEY_SPACE)) { // press space to continue play
            isPaused = false; // false = resume game
            return;
        }
        if (IsKeyPressed(KEY_ESCAPE)) { // press escape while pause to exit
            shouldExit = true; // true = exit game loop
            return;
        }
        return; // stop move and timer while pause
    }

    if (countdown > 0) {
        countdown -= dt; // count down going down
        if (countdown < 0) countdown = 0; // no negative countdown
    }
    else {
        if (trafficDelay > 0) {
            trafficDelay -= dt; // count down 1s after GO! before traffic starts
            if (trafficDelay < 0) trafficDelay = 0;
        }
        if (musicDelay > 0) {
            musicDelay -= dt; // count down 3s after GO! before music starts
            if (musicDelay < 0) musicDelay = 0;
        }

        roadSpeed += 8 * dt; // road going faster slowly (+8 px/s per sec)
        if (roadSpeed > 400) roadSpeed = 400; // cap max road speed at 400 px/s
        verticalmove += roadSpeed * dt;
        if (verticalmove >= 70) verticalmove -= 70; // loop 70px road stripe pattern
        score += (roadSpeed / 150.0f) * 3 * dt; // add score when driving (3 pts/s at 150 speed)

        // Car movement (lane movement)
        if (IsKeyPressed(KEY_RIGHT) && playerLane < 4) playerLane++; // move car right if not at right edge (4)
        if (IsKeyPressed(KEY_LEFT) && playerLane > 0) playerLane--; // move car left if not at left edge (0)

        // move and spawn enemy car only after 1s delay once GO! start
        if (trafficDelay == 0) {
            for (int i = 0; i < enemyCount; i++) {
                enemyY[i] += (roadSpeed + 30) * dt;             // enemy car moves 30 px/s faster than road
                if (enemyY[i] > 450) {                         // past 450 window height
                    enemyLane[i] = GetRandomValue(0, 4); // pick new random lane
                    enemyType[i] = GetRandomValue(0, enemyTypeCount - 1); // pick new random car type
                    enemyY[i] = -carHeight[enemyType[i]] - GetRandomValue(100, 300); // spawn 100..300px above screen again
                    while (!IsSpawnSafe(enemyLane[i], enemyY[i], carHeight[enemyType[i]],
                        enemyLane, enemyY, carHeight, enemyType, i, enemyCount))
                        enemyY[i] -= 150; // push 150px higher up if too close to another car
                }
            }

            // check if player hit enemy car (30px x 50px hitbox centered in lane)
            Rectangle playerCar = { 185.0f + playerLane * 100.0f, 350.0f, 30.0f, 50.0f }; // (x, y, width, height); player hitbox
            for (int i = 0; i < enemyCount; i++) {
                Rectangle enemyCar = { 200.0f + enemyLane[i] * 100.0f - carWidth[enemyType[i]] / 2.0f,
                                       enemyY[i], carWidth[enemyType[i]], carHeight[enemyType[i]] }; // (x, y, width, height); enemy hitbox
                if (CheckCollisionRecs(playerCar, enemyCar)) { // true = player hitbox overlaps enemy hitbox
                    Rectangle hitArea = GetCollisionRec(playerCar, enemyCar); // find exact hit spot
                    float hx = hitArea.width > 0.0f ? (hitArea.x + hitArea.width * 0.5f) : (playerCar.x + playerCar.width * 0.5f);
                    float hy = hitArea.height > 0.0f ? (hitArea.y + hitArea.height * 0.5f) : playerCar.y;
                    PlaySoundEffect(crashSfx, soundOn); // play crash sound when car hit
                    UpdateBestScore(bestScore, score, highScoreFile);
                    TriggerCrashImpact(hx, hy, crashActive, hitStopTimer, crashTransitionDelay,
                        shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks); // start shake, spark, and hit-stop delay
                    break;
                }
            }
        }
    }
}

// setting screen click logic
void UpdateSettingsScreen(int& screen, bool& soundOn, Vector2 mouse,
    Rectangle soundButton, Rectangle returnButton)
{
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { // true = left clicked on setting screen
        if (CheckCollisionPointRec(mouse, soundButton)) soundOn = !soundOn; // flips true <-> false
        else if (CheckCollisionPointRec(mouse, returnButton)) screen = 1; // back to main menu when click return
    }
}

// game over screen timer and button click logic
void UpdateGameOverScreen(int& screen, bool& shouldExit, float& gameOverButtonDelay, Vector2 mouse,
    Rectangle retryButton, Rectangle exitButton,
    int& playerLane, float& roadSpeed, float& score,
    float& verticalmove, float& countdown, float& trafficDelay, float& musicDelay, bool& isPaused,
    bool& crashActive, float& hitStopTimer, float& crashTransitionDelay,
    float& shakeTimer, float& shakeMagnitude, float& flashTimer,
    float& impactX, float& impactY, CrashSpark sparks[],
    int enemyLane[], int enemyType[], float enemyY[], float carHeight[],
    int enemyTypeCount, int enemyCount, float dt)
{
    if (gameOverButtonDelay > 0) {
        gameOverButtonDelay -= dt; // count down before button show
        if (gameOverButtonDelay < 0) gameOverButtonDelay = 0;
        return; // not click button while not show yet
    }

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) { // true = left clicked on game over screen
        if (CheckCollisionPointRec(mouse, retryButton)) { // true = clicked retry button
            ResetGameRound(playerLane, roadSpeed, score, verticalmove, countdown,
                trafficDelay, musicDelay, isPaused, crashActive, hitStopTimer, crashTransitionDelay,
                shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks,
                enemyLane, enemyType, enemyY, carHeight, enemyTypeCount, enemyCount);
            screen = 2; // play again
        }
        else if (CheckCollisionPointRec(mouse, exitButton)) shouldExit = true; // true = exit game loop
    }
}

void DrawIntroScreen(float alpha, float transition)
{
    ClearBackground(BLACK);
    DrawText("Highway Racer!", 205, 200, 50, Fade(RED, alpha / 255.0f)); // draw text takes 5 parameters (50px font)
    DrawRectangle(0, 0, 800, 450, Fade(BLACK, transition));              // takes 5 paramentes (800x450 fade)
}

void DrawMenuScreen(int screenWidth, int screenHeight, Texture2D bg, Vector2 mouse,
    Rectangle start, Rectangle setting, Rectangle exit)
{
    ClearBackground(BLACK);
    DrawTexturePro(bg, { 0, 0, (float)bg.width, (float)bg.height }, // { sourceX, sourceY, sourceWidth, sourceHeight }; draw background image stretch to screen
        { 0, 0, (float)screenWidth, (float)screenHeight }, { 0, 0 }, 0.0f, WHITE); // { destX, destY, destWidth, destHeight }, { originX, originY }

    const char* titleText = "HIGHWAY RACER";
    int titleFontSize = 42, titleX = (screenWidth - MeasureText(titleText, titleFontSize)) / 2; // center title x (42px font)
    DrawText(titleText, titleX + 3, 78, titleFontSize, Fade(BLACK, 0.75f)); // 3px shadow at 75% opacity
    DrawText(titleText, titleX, 75, titleFontSize, WHITE); // y=75px

    DrawCenteredButton(start, "START", 20, Fade(BLACK, 0.70f), ORANGE, WHITE, mouse); // 20px font, 70% dark fill
    DrawCenteredButton(setting, "SETTINGS", 20, Fade(BLACK, 0.70f), ORANGE, WHITE, mouse);
    DrawCenteredButton(exit, "EXIT", 20, Fade(BLACK, 0.70f), ORANGE, WHITE, mouse);
}

// draw selection screen with top start button and 3 car red, green, blue
void DrawSelectionScreen(int screenWidth, int screenHeight, Texture2D bg, Vector2 mouse,
    int selectedCar, Rectangle topStartButton, Rectangle carCards[])
{
    const char* carNames[3] = { "RED", "GREEN", "BLUE" }; // 3 car color name
    Color accentColors[3] = { { 225, 45, 55, 255 },{ 45, 195, 85, 255 },{ 55, 135, 235, 255 } }; // highlight color for each card; each is (red, green, blue, opacity)

    ClearBackground(BLACK);
    if (bg.id != 0) // true = background texture loaded
        DrawTexturePro(bg, { 0, 0, (float)bg.width, (float)bg.height }, // { sourceX, sourceY, sourceWidth, sourceHeight }
            { 0, 0, (float)screenWidth, (float)screenHeight }, { 0, 0 }, 0.0f, WHITE); // { destX, destY, destWidth, destHeight }, { originX, originY }
    DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.55f)); // 55% dark layer so car box pop clear

    // start button on top side
    DrawCenteredButton(topStartButton, "START", 22, Fade(BLACK, 0.80f), GOLD, WHITE, mouse); // 22px font, 80% dark fill

    for (int i = 0; i < 3; i++) { // loop 3 car card
        bool isSelected = (selectedCar == i); // true = this car is picked
        bool isHovered = CheckCollisionPointRec(mouse, carCards[i]); // true = mouse hovering card

        Color cardFill = isSelected ? Fade(accentColors[i], 0.30f) : Fade(BLACK, 0.75f); // 30% color fill when pick, 75% dark normal
        Color cardBorder = isSelected ? GOLD : (isHovered ? ORANGE : LIGHTGRAY);
        float borderThick = isSelected ? 3.5f : 2.0f; // 3.5px border when pick, 2px normal

        DrawRectangleRounded(carCards[i], 0.14f, 8, cardFill);
        DrawRectangleRoundedLinesEx(carCards[i], 0.14f, 8, borderThick, cardBorder);

        Rectangle previewRect = { carCards[i].x + (carCards[i].width - 48.0f) / 2.0f,
                                carCards[i].y + 24.0f, 48.0f, 84.0f }; // (x, y, width, height); 48px x 84px car sample box inside card
        DrawSubstitutePlayerCar(previewRect, i); // draw sample car in red, green, or blue

        int labelSize = 22; // 22px label
        int labelX = (int)(carCards[i].x + (carCards[i].width - MeasureText(carNames[i], labelSize)) / 2.0f); // center car text x
        int labelY = (int)(carCards[i].y + carCards[i].height - 46.0f);
        DrawText(carNames[i], labelX, labelY, labelSize, isSelected ? GOLD : WHITE);

        if (isSelected) { // true = show SELECTED tag under chosen car
            const char* pickedText = "SELECTED";
            int pickedX = (int)(carCards[i].x + (carCards[i].width - MeasureText(pickedText, 14)) / 2.0f);
            DrawText(pickedText, pickedX, labelY + 24, 14, accentColors[i]); // 14px font
        }
    }
}

void DrawGameplayScreen(int screenWidth, int screenHeight, float verticalmove,
    float countdown, float trafficDelay, bool isPaused,
    bool crashActive, float shakeTimer, float shakeMagnitude,
    float flashTimer, float impactX, float impactY, CrashSpark sparks[],
    int playerLane, float score, int bestScore, int selectedCar,
    int enemyLane[], int enemyType[], float enemyY[],
    float carWidth[], float carHeight[], Color carColors[],
    int enemyCount, Texture2D playerTexture, Texture2D enemyTextures[])
{
    int phaseIdx = 0; // 0 = day, 1 = sunset, 2 = night
    DayCycleTheme dayTheme = GetDayCycleTheme(score, phaseIdx); // get road color and light state at 200+ score

    float camOffsetX = 0.0f;
    float camOffsetY = 0.0f;
    if (shakeTimer > 0.0f) {
        float strength = shakeMagnitude * (shakeTimer / 0.42f); // shake calm down smooth over 0.42s
        camOffsetX = (float)GetRandomValue(-100, 100) / 100.0f * strength; // random x shake
        camOffsetY = (float)GetRandomValue(-100, 100) / 100.0f * strength; // random y shake
    }

    ClearBackground({ 28, 18, 46, 255 }); // (red, green, blue, opacity)

    Camera2D worldCam = { 0 }; // { 0 } = default camera state
    worldCam.target = { 0.0f, 0.0f }; // (x, y)
    worldCam.offset = { camOffsetX, camOffsetY }; // (x, y); shake road, car, and spark together
    worldCam.rotation = 0.0f;
    worldCam.zoom = 1.0f;

    BeginMode2D(worldCam);

    DrawEnhancedRoadAndSidelines(screenWidth, screenHeight, verticalmove, dayTheme); // draw road and green side with day cycle

    // enemy car show and move after 1s when GO! start
    if (countdown == 0 && trafficDelay == 0) {
        for (int i = 0; i < enemyCount; i++) {
            int t = enemyType[i];
            Rectangle enemyRect = { 200.0f + enemyLane[i] * 100.0f - carWidth[t] / 2.0f,
                                   enemyY[i], carWidth[t], carHeight[t] }; // (x, y, width, height); center on lane (200 + lane*100)
            DrawFrontHeadlightGlow(enemyRect, true, dayTheme.lightsOn, dayTheme.nightIntensity); // true = enemy faces down; draw front beam and glow
            if (enemyTextures[t].id != 0) // true = png texture loaded, false = use drawn fallback
                DrawTexturePro(enemyTextures[t], { 0, 0, (float)enemyTextures[t].width, (float)enemyTextures[t].height }, // { sourceX, sourceY, sourceWidth, sourceHeight }
                    enemyRect, { 0, 0 }, 0.0f, WHITE); // { originX, originY }
            else // else draw drawn car shape
                DrawSubstituteEnemyVehicle(enemyRect, t, carColors[t]);
        }
    }

    // player car draw at full car size (40px x 70px, y=350px)
    Rectangle playerRect = { 180.0f + playerLane * 100.0f, 350.0f, 40.0f, 70.0f }; // (x, y, width, height)
    DrawFrontHeadlightGlow(playerRect, false, dayTheme.lightsOn, dayTheme.nightIntensity); // false = player faces up; draw front beam and glow
    if (playerTexture.id != 0) // true = player png loaded, false = use drawn fallback
        DrawTexturePro(playerTexture, { 0, 0, (float)playerTexture.width, (float)playerTexture.height }, // { sourceX, sourceY, sourceWidth, sourceHeight }
            playerRect, { 0, 0 }, 0.0f, WHITE); // { originX, originY }
    else // else draw drawn player car with pick color
        DrawSubstitutePlayerCar(playerRect, selectedCar);

    // evening / night mood tint over world
    if (dayTheme.darknessOverlay > 0.0f) {
        Color tintCol = (phaseIdx == 1) ? Color{ 45, 18, 28, 255 } : Color{ 8, 12, 28, 255 }; // phaseIdx == 1 true = sunset tint, false = night tint; each is (red, green, blue, opacity)
        DrawRectangle(0, 0, screenWidth, screenHeight, Fade(tintCol, dayTheme.darknessOverlay));
    }

    if (countdown == 0 && trafficDelay == 0) {
        for (int i = 0; i < enemyCount; i++) {
            int t = enemyType[i];
            Rectangle enemyRect = { 200.0f + enemyLane[i] * 100.0f - carWidth[t] / 2.0f,
                                   enemyY[i], carWidth[t], carHeight[t] }; // (x, y, width, height)
            DrawCarBrightLampsAboveTint(enemyRect, true, dayTheme.lightsOn, dayTheme.nightIntensity); // true = enemy faces down
        }
    }
    DrawCarBrightLampsAboveTint(playerRect, false, dayTheme.lightsOn, dayTheme.nightIntensity); // false = player faces up

    DrawCrashFlashAndSparks(crashActive, flashTimer, impactX, impactY, sparks); // draw flash and spark at crash spot

    EndMode2D();

    // score and best score box on top right corner
    const char* scoreStr = TextFormat("SCORE: %d", (int)score);
    const char* bestStr = TextFormat("BEST: %d", bestScore);
    int scoreWidth = MeasureText(scoreStr, 20); // 20px font
    int bestWidth = MeasureText(bestStr, 18); // 18px font
    int boxW = (scoreWidth > bestWidth ? scoreWidth : bestWidth) + 16; // 16px horizontal padding so box fits bigger text

    DrawRectangle(screenWidth - boxW - 10, 10, boxW, 30, Fade(BLACK, 0.7f)); // 10px margin, 30px tall, 70% dark fill
    DrawText(scoreStr, screenWidth - boxW - 2, 15, 20, WHITE);

    DrawRectangle(screenWidth - boxW - 10, 44, boxW, 26, Fade(BLACK, 0.7f)); // 26px tall, 70% dark fill
    DrawText(bestStr, screenWidth - boxW - 2, 48, 18, GOLD);

    // count down number
    if (countdown > 0) {
        const char* cdText = TextFormat("%d", (int)(countdown + 0.99f)); // d for integer in count down .... 3 2 1 as countdown was in float
        DrawText(cdText, (800 - MeasureText(cdText, 50)) / 2, 195, 50, YELLOW); // 50px font, y=195px
    }

    // dark grey transparent pause box when game pause
    if (isPaused) { // true = draw pause overlay
        Color darkGreyTransparent = { 64, 64, 64, 175 }; // dark grey see-through color (red, green, blue, opacity)
        DrawRectangle(0, 0, screenWidth, screenHeight, darkGreyTransparent); // cover full screen

        const char* pausedText = "Paused";
        int pausedFontSize = 48; // 48px font
        int pausedX = (screenWidth - MeasureText(pausedText, pausedFontSize)) / 2; // put Paused in middle x
        DrawText(pausedText, pausedX, 175, pausedFontSize, WHITE); // y=175px

        const char* line1 = "press space to continue";
        const char* line2 = "escape to exit";
        int hintFontSize = 20; // 20px font
        int line1X = (screenWidth - MeasureText(line1, hintFontSize)) / 2; // center line 1 x
        int line2X = (screenWidth - MeasureText(line2, hintFontSize)) / 2; // center line 2 x
        DrawText(line1, line1X, screenHeight - 62, hintFontSize, WHITE); // first bottom line (62px up)
        DrawText(line2, line2X, screenHeight - 34, hintFontSize, WHITE); // second bottom line (34px up)
    }
}

void DrawSettingsScreen(bool soundOn, Rectangle soundButton, Rectangle returnButton)
{
    ClearBackground(BLACK);
    DrawText("SETTINGS SCREEN", 250, 70, 30, WHITE); // 30px font
    DrawRectangleRec(soundButton, GRAY);
    DrawText(soundOn ? "SOUND: ON" : "SOUND: OFF", soundOn ? 345 : 335, 195, 20, WHITE); // true = SOUND: ON, false = SOUND: OFF (20px font)
    DrawRectangleRec(returnButton, RED);
    DrawText("RETURN", 360, 280, 20, WHITE); // 20px font
}

void DrawGameOverScreen(int screenWidth, int screenHeight, Texture2D crashedBg,
    float score, int bestScore, float gameOverButtonDelay,
    Rectangle retryButton, Rectangle exitButton)
{
    ClearBackground(BLACK);
    if (crashedBg.id != 0) // true = crash background loaded
        DrawTexturePro(crashedBg, { 0, 0, (float)crashedBg.width, (float)crashedBg.height }, // { sourceX, sourceY, sourceWidth, sourceHeight }
            { 0, 0, (float)screenWidth, (float)screenHeight }, { 0, 0 }, 0.0f, WHITE); // { destX, destY, destWidth, destHeight }, { originX, originY }
    DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.35f)); // 35% dark tint so text easy to see

    DrawText("GAME OVER", 277, 107, 45, Fade(BLACK, 0.75f)); // 2px shadow at 75% opacity, 45px font
    DrawText("GAME OVER", 275, 105, 45, RED);
    DrawText(TextFormat("FINAL SCORE: %d", (int)score), 292, 177, 25, Fade(BLACK, 0.75f)); // 2px shadow at 75% opacity, 25px font
    DrawText(TextFormat("FINAL SCORE: %d", (int)score), 290, 175, 25, WHITE);
    DrawText(TextFormat("BEST SCORE: %d", bestScore), 292, 214, 24, Fade(BLACK, 0.75f)); // 2px shadow at 75% opacity, 24px font
    DrawText(TextFormat("BEST SCORE: %d", bestScore), 290, 212, 24, GOLD);

    // show retry and exit button only after delay
    if (gameOverButtonDelay <= 0.0f) { // true = delay finished, show buttons
        DrawRectangleRec(retryButton, DARKGREEN);
        DrawText("RETRY", 310, 292, 20, WHITE); // 20px font
        DrawRectangleRec(exitButton, MAROON);
        DrawText("EXIT", 430, 292, 20, WHITE); // 20px font
    }
}

void UnloadGameTextures(Texture2D& bg, Texture2D& crashedBg,
    Texture2D& playerTexture, Texture2D enemyTextures[], int enemyTypeCount)
{
    if (playerTexture.id != 0) UnloadTexture(playerTexture); // unload only if texture exist
    for (int i = 0; i < enemyTypeCount; i++)
        if (enemyTextures[i].id != 0) UnloadTexture(enemyTextures[i]); // free each enemy texture
    if (crashedBg.id != 0) UnloadTexture(crashedBg); // free crash background texture
    UnloadTexture(bg); // free menu background texture
}

int main() {
    const int screenWidth = 800, screenHeight = 450, enemyTypeCount = 4, enemyCount = 5, carOptionCount = 3; // 800x450 window, 4 enemy types, 5 enemies, 3 car choice
    const char* highScoreFile = "bscore"; // file name where best score save

    int screen = 0, playerLane = 2, selectedCar = 0; // start screen 0, mid lane 2, red car 0 (0 red, 1 green, 2 blue)
    float alpha = 0, transition = 0, countdown = 0, verticalmove = 0; // alpha: controls visibility or transperncy of color | transition: moveing from 1 screen to another | verticalmove: for infinite road moving
    float trafficDelay = 1.0f, musicDelay = 3.0f, gameOverButtonDelay = 0.0f; // wait time after countdown and game over (in seconds)
    float roadSpeed = 150, score = 0; // 150 px/s start speed
    int bestScore = LoadBestScore(highScoreFile); // load old best score from file at start
    bool shouldExit = false, soundOn = true, isPaused = false; // true/false flags for exit, sound on/off, and pause state

    bool crashActive = false; // true = crash effect running before screen 4, false = normal play
    float hitStopTimer = 0.0f, crashTransitionDelay = 0.0f; // brief hit-stop and delay before game over (in seconds)
    float shakeTimer = 0.0f, shakeMagnitude = 0.0f, flashTimer = 0.0f; // screen shake (s, px) and impact flash timer (s)
    float impactX = 0.0f, impactY = 0.0f; // where two car hit
    CrashSpark sparks[MAX_CRASH_SPARKS] = { 0 }; // { 0 } = zero out all spark entries; flying spark list

    int enemyLane[enemyCount], enemyType[enemyCount];
    float enemyY[enemyCount];

    // 0 = Taxi, 1 = Van, 2 = Truck, 3 = Normal Car
    float carWidth[enemyTypeCount] = { 40, 45, 50, 40 }; // px width per type
    float carHeight[enemyTypeCount] = { 60, 75, 90, 65 }; // px height per type
    Color carColors[enemyTypeCount] = { YELLOW, BLUE, GREEN, SKYBLUE };

    // middle menu button position (width 160 -> x = (800 - 160) / 2 = 320)
    float btnWidth = 160.0f, btnHeight = 50.0f, btnX = (screenWidth - btnWidth) / 2.0f;
    Rectangle start = { btnX, 185.0f, btnWidth, btnHeight }; // (x, y, width, height)
    Rectangle setting = { btnX, 250.0f, btnWidth, btnHeight }; // (x, y, width, height)
    Rectangle exit = { btnX, 315.0f, btnWidth, btnHeight }; // (x, y, width, height)
    Rectangle topStartButton = { btnX, 30.0f, btnWidth, btnHeight }; // (x, y, width, height); top start button on selection screen
    Rectangle carCards[carOptionCount] = {
        { 110.0f, 125.0f, 165.0f, 235.0f }, // (x, y, width, height); red car box (165x235)
        { 317.5f, 125.0f, 165.0f, 235.0f }, // (x, y, width, height); green car box (165x235)
        { 525.0f, 125.0f, 165.0f, 235.0f }  // (x, y, width, height); blue car box (165x235)
    };
    Rectangle soundButton = { 320, 180, 160, 50 }; // (x, y, width, height)
    Rectangle returnButton = { 320, 265, 160, 50 }; // (x, y, width, height)
    Rectangle retryButton = { 300, 280, 90, 45 }; // (x, y, width, height)
    Rectangle exitButton = { 410, 280, 90, 45 }; // (x, y, width, height)

    InitWindow(screenWidth, screenHeight, "Highway Racer"); // width and height
    SetExitKey(KEY_NULL); // put after InitWindow so escape pause game not close window
    InitAudioDevice(); // start audio device for music playback
    SetTargetFPS(60); // run game at 60 frame every second

    Music menuMusic = LoadMusicStream("menu_music.ogg"); // menu music file in same folder
    Music gameMusic = LoadMusicStream("gameplay_music.ogg"); // gameplay music file in same folder
    Sound buttonClickSfx = LoadSound("undertale-battle-start.ogg"); // button click sound in same folder
    Sound crashSfx = LoadSound("undertale-death.ogg"); // crash sound file in same folder
    menuMusic.looping = true; // true = loop menu music
    gameMusic.looping = true; // true = loop gameplay music

    Texture2D bg = LoadTexture("background.jpeg");
    Texture2D crashedBg = LoadTexture("crashed.jpg");
    Texture2D playerTexture = LoadWhiteTransparentTexture("player_car.png");
    Texture2D enemyTextures[enemyTypeCount] = {
        LoadWhiteTransparentTexture("enemy_taxi.png"),
        LoadWhiteTransparentTexture("enemy_van.png"),
        LoadWhiteTransparentTexture("enemy_truck.png"),
        LoadWhiteTransparentTexture("enemy_car.png")
    };

    SpawnEnemies(enemyLane, enemyType, enemyY, carHeight, enemyTypeCount, enemyCount, true); // true = initial start traffic

    while (!WindowShouldClose() && !shouldExit) { // main game loop until window close or exit clicked
        float dt = GetFrameTime(); // time pass since last frame
        Vector2 mouse = GetMousePosition(); // data type that stores 2 values x and y cordinate

        if (screen == 0) // whether game on intro screen
            UpdateIntroScreen(screen, alpha, transition, dt);
        else if (screen == 1) // whether game on menu screen
            UpdateMenuScreen(screen, shouldExit, mouse, start, setting, exit,
                soundOn, buttonClickSfx);
        else if (screen == 2) // whether game on gameplay screen
            UpdateGameplayScreen(screen, shouldExit, isPaused, crashActive, hitStopTimer, crashTransitionDelay,
                shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks,
                playerLane, roadSpeed, score, bestScore, highScoreFile,
                verticalmove, countdown, trafficDelay, musicDelay, gameOverButtonDelay, soundOn, crashSfx,
                enemyLane, enemyType, enemyY, carWidth, carHeight, enemyTypeCount, enemyCount, dt);
        else if (screen == 3) // whether game on settings screen
            UpdateSettingsScreen(screen, soundOn, mouse, soundButton, returnButton);
        else if (screen == 4) // whether game on game over screen
            UpdateGameOverScreen(screen, shouldExit, gameOverButtonDelay, mouse, retryButton, exitButton,
                playerLane, roadSpeed, score, verticalmove, countdown,
                trafficDelay, musicDelay, isPaused, crashActive, hitStopTimer, crashTransitionDelay,
                shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks,
                enemyLane, enemyType, enemyY, carHeight, enemyTypeCount, enemyCount, dt);
        else if (screen == 5) // whether game on selection screen
            UpdateSelectionScreen(screen, selectedCar, mouse, topStartButton, carCards, carOptionCount,
                soundOn, buttonClickSfx,
                playerLane, roadSpeed, score, verticalmove, countdown,
                trafficDelay, musicDelay, isPaused, crashActive, hitStopTimer, crashTransitionDelay,
                shakeTimer, shakeMagnitude, flashTimer, impactX, impactY, sparks,
                enemyLane, enemyType, enemyY, carHeight, enemyTypeCount, enemyCount);

        UpdateScreenMusic(screen, soundOn, isPaused, crashActive, countdown, musicDelay, menuMusic, gameMusic); // update menu and game music loop

        BeginDrawing(); // start drawing

        if (screen == 0) DrawIntroScreen(alpha, transition);
        else if (screen == 1) DrawMenuScreen(screenWidth, screenHeight, bg, mouse, start, setting, exit);
        else if (screen == 2) DrawGameplayScreen(screenWidth, screenHeight, verticalmove,
            countdown, trafficDelay, isPaused, crashActive, shakeTimer, shakeMagnitude,
            flashTimer, impactX, impactY, sparks, playerLane, score, bestScore, selectedCar,
            enemyLane, enemyType, enemyY, carWidth, carHeight, carColors, enemyCount, playerTexture, enemyTextures);
        else if (screen == 3) DrawSettingsScreen(soundOn, soundButton, returnButton);
        else if (screen == 4) DrawGameOverScreen(screenWidth, screenHeight, crashedBg,
            score, bestScore, gameOverButtonDelay, retryButton, exitButton);
        else if (screen == 5) DrawSelectionScreen(screenWidth, screenHeight, bg, mouse,
            selectedCar, topStartButton, carCards);

        EndDrawing(); // finish drawing
    }

    if (crashSfx.frameCount > 0) UnloadSound(crashSfx); // free crash sound memory
    if (buttonClickSfx.frameCount > 0) UnloadSound(buttonClickSfx); // free button sound memory
    if (menuMusic.stream.buffer != nullptr) UnloadMusicStream(menuMusic);
    if (gameMusic.stream.buffer != nullptr) UnloadMusicStream(gameMusic);
    CloseAudioDevice();
    UnloadGameTextures(bg, crashedBg, playerTexture, enemyTextures, enemyTypeCount); // clean up all textures
    CloseWindow(); // close game window
    return 0;
}