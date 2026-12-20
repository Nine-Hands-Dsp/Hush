#pragma once
// Reperes de Hush v2 (Hush_Mockup_Design_v001) dans le repere du plugin :
// image 1235 x 1800 / 2 = 617,5 x 900 unites (y = y de la maquette - 1,59, divise par 2).
// Calques generes par tools/make_art.py (voir tools/layout.json).
namespace Layout
{
constexpr float W = 617.5f, H = 900.0f;

// potards (calques Knobsmith 800 x 800, couronne utile = 793 px)
constexpr float knobY = 181.65f, knobR = 58.75f, knobBox = 118.54f;
constexpr float knobX[3] = { 138.75f, 308.75f, 478.75f };

// ecran des presets (decoupe dans le boitier)
constexpr float screenX0 = 153.625f, screenY0 = 489.65f, screenX1 = 463.875f, screenY1 = 523.65f;

// LED
constexpr float ledX = 308.75f, ledY = 599.15f, ledOnSize = 34.75f;
constexpr float ledGlowBox[4]   = { 239.5f, 530.5f, 138.5f, 139.0f };

// poussoir LEARN
constexpr float learnX = 495.0f, learnY = 630.95f, learnR = 31.25f;
constexpr float learnOnW = 62.5f, learnOnH = 63.5f;
constexpr float learnGlowBox[4] = { 400.0f, 536.0f, 191.0f, 190.0f };

// switch AUTO / HOLD (2 images : haut = AUTO, bas = HOLD)
constexpr float switchBox[4] = { 100.625f, 593.125f, 144.375f, 667.37f };

// footswitch
constexpr float fsX = 308.77f, fsY = 738.33f, footR = 37.975f;   // footswitch reduit de 30 %

// logos (vectoriels)
// logo .hush. reduit de 20 % autour de son centre (308,76 / 404,27)
constexpr float hushLogo[4] = { 180.82f, 363.54f, 436.69f, 445.0f };
constexpr float nhLogo[4]   = { 196.2f, 850.9f, 421.3f, 871.2f };

// fenetre (format simple) : 493 / 719 / 958 px de haut, 60 % = 493
constexpr int heights[3] = { 493, 719, 958 };
constexpr int defaultH = 493, maxH = 1437;
} // namespace Layout
