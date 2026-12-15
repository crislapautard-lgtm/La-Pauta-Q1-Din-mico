#pragma once
#include <JuceHeader.h>
#include "../Dsp.h"

// Colores, tipografia y formato de valores de toda la interfaz.
namespace ui
{
// Tamano logico: todo se dibuja a esta medida y luego se escala.
constexpr int baseW = 1100, baseH = 680, headerH = 52, panelH = 190;

const juce::Colour background (0xff0c0e13), header (0xff141821), panel (0xff161a23), control (0xff222835),
                   line (0xff2e3646), textDim (0xff97a1b6), textMain (0xfff0f3fa),
                   accent (0xffffd166), teal (0xff4fd1c5), cut (0xffff9460), boost (0xff6ee7a8),
                   sideChain (0xffc99bff);

inline juce::Colour bandColour (int i)
{
    static const juce::uint32 cols[] = { 0xff4fd1c5, 0xffff7d9c, 0xff8ea2ff, 0xffffa65c,
                                         0xff9be36d, 0xffd58cff, 0xff55bfff, 0xffffe26f };
    return juce::Colour (cols[(i < 0 ? 0 : i) % 8]);
}

inline juce::Colour channelColour (int c)
{
    static const juce::uint32 cols[] = { 0xffffd166, 0xff5ab8ff, 0xffff6b7a, 0xff6ee7a8, 0xffc99bff };
    return juce::Colour (cols[juce::jlimit (0, 4, c)]);
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::String formatHz (double hz)
{
    if (hz >= 10000.0) return juce::String (hz / 1000.0, 1) + " kHz";
    if (hz >= 1000.0)  return juce::String (hz / 1000.0, 2) + " kHz";
    if (hz >= 100.0)   return juce::String (juce::roundToInt (hz)) + " Hz";
    return juce::String (hz, 1) + " Hz";
}

inline juce::String formatDb (double db)
{
    if (std::abs (db) < 0.05) db = 0.0;
    return (db > 0 ? "+" : "") + juce::String (db, 1) + " dB";
}

inline bool hasGain (int type) { return type <= eq::HighShelf; }
}
