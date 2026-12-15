// Pruebas de La Pauta Q1 Dinamico: DSP, proceso, estado e interfaz.
// Con la variable LAPAUTA_SHOTS=<carpeta> guarda ademas capturas de la interfaz.
#include "PluginEditor.h"
#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::printf ("FALLO linea %d: %s\n", __LINE__, #cond); } } while (false)

static constexpr double sr = 48000.0;

// Nivel de salida (dB, pico) de una senoide de -12 dBFS tras estabilizarse.
static double tone (EqProcessor& p, double hz, int block = 512, double amp = 0.25)
{
    juce::AudioBuffer<float> buffer (p.getTotalNumInputChannels(), block);
    juce::MidiBuffer midi;
    double phase = 0, peak = 0;
    for (int n = 0; n < 160; ++n)
    {
        buffer.clear();
        for (int i = 0; i < block; ++i, phase += juce::MathConstants<double>::twoPi * hz / sr)
            for (int c = 0; c < 2; ++c)
                buffer.setSample (c, i, (float) (amp * std::sin (phase)));
        p.processBlock (buffer, midi);
        if (n > 120) peak = juce::jmax (peak, (double) buffer.getMagnitude (0, 0, block));
    }
    return juce::Decibels::gainToDecibels (peak / amp);
}

static std::unique_ptr<EqProcessor> make()
{
    auto p = std::make_unique<EqProcessor>();
    p->setRateAndBufferSizeDetails (sr, 512);
    p->prepareToPlay (sr, 512);
    return p;
}

static void testFilters()
{
    auto p = make();
    CHECK (std::abs (tone (*p, 1000)) < 0.05);
    auto b = p->addBand (1000, 6, eq::Bell);
    CHECK (std::abs (tone (*p, 1000) - 6.0) < 0.1);
    CHECK (std::abs (b->responseDb (1000, sr, 0) - 6.0) < 0.01);
    CHECK (std::abs (b->response (sr, 0).db (std::tan (eq::kPi * 1000 / sr)) - 6.0) < 0.01);
    b->gain = -9;                       // la cache de coeficientes debe actualizarse
    CHECK (std::abs (tone (*p, 1000) + 9.0) < 0.1);
    b->type = eq::LowCut; b->q = 0.7071f; b->slope = 1;
    CHECK (tone (*p, 100) < -60.0);
    b->enabled = false;
    CHECK (std::abs (tone (*p, 100)) < 0.05);
}

static void testDynamics (bool linear)
{
    auto p = make();
    p->setLinear (linear);
    auto b = p->addBand (1000, 0, eq::Bell);
    b->dynamic = true; b->threshold = -40; b->range = -8;
    CHECK (std::abs (tone (*p, 1000) + 8.0) < 0.4);
    CHECK (b->liveGain < -7.5f);
    CHECK (b->level > -20.0f);
    CHECK (std::abs (tone (*p, 1000, 512, 0.001)) < 0.1);   // bajo el umbral: nada
    CHECK (std::abs (b->liveGain.load()) < 0.05f);

    tone (*p, 1000);
    p->bypass = true;                    // en bypass los medidores quedan en reposo
    tone (*p, 1000);
    CHECK (b->liveGain == 0.0f);
}

static void testLinearPhase()
{
    auto p = make();
    p->setLinear (true);
    CHECK (p->getLatencySamples() == eq::LinearPhase::latency);
    auto b = p->addBand (1000, 6, eq::Bell);
    CHECK (std::abs (tone (*p, 1000) - 6.0) < 0.2);
    b->channel = eq::Left;               // camino con canales separados
    CHECK (std::abs (tone (*p, 1000) - 6.0) < 0.2);
    b->channel = eq::Side;               // senal mono: el lado no cambia nada
    CHECK (std::abs (tone (*p, 1000)) < 0.2);
}

static void testState()
{
    auto a = make();
    auto b = a->addBand (250, -4, eq::LowShelf);
    a->addBand (4000, 3, eq::Bell);
    b->dynamic = true; b->range = -5; b->sidechain = true;
    a->outputGain = -2; a->uiWidth = 1320; a->analyzerMode = 1; a->dbRange = 30;
    juce::MemoryBlock data;
    a->getStateInformation (data);
    auto c = make();
    c->setStateInformation (data.getData(), (int) data.getSize());
    const auto list = c->getBands();
    CHECK (list->size() == 2);
    CHECK ((*list)[0]->freq == 250.0f && (*list)[0]->dynamic && (*list)[0]->sidechain && (*list)[0]->range == -5.0f);
    CHECK ((*list)[0]->colour != (*list)[1]->colour);
    CHECK (c->outputGain == -2.0f && c->uiWidth == 1320 && c->analyzerMode == 1 && c->dbRange == 30);

    // Proyecto guardado con la version 1.0 (sin los atributos nuevos).
    juce::XmlElement old ("LAPAUTAEQ");
    old.createNewChildElement ("BAND")->setAttribute ("freq", 500);
    old.createNewChildElement ("BAND")->setAttribute ("freq", 900);
    juce::MemoryBlock oldData;
    juce::AudioProcessor::copyXmlToBinary (old, oldData);
    c->setStateInformation (oldData.getData(), (int) oldData.getSize());
    CHECK (c->getBands()->size() == 2 && c->uiWidth == 1100 && c->dbRange == 18);
    CHECK ((*c->getBands())[1]->colour == 1);
}

static void shot (juce::Component& c, const juce::String& name)
{
    const char* dir = std::getenv ("LAPAUTA_SHOTS");
    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    CHECK (image.isValid());
    if (dir == nullptr) return;
    juce::File file = juce::File (juce::String (dir)).getChildFile (name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat().writeImageToStream (image, stream);
}

static void testEditor()
{
    auto p = make();
    {
        EqEditor empty (*p);
        empty.refreshNow();
        shot (empty, "vacio");
    }
    auto low = p->addBand (32, 0, eq::LowCut);
    low->slope = 1;
    p->addBand (130, 4.5f, eq::LowShelf);
    auto dyn = p->addBand (520, -2.0f, eq::Bell);
    dyn->dynamic = true; dyn->threshold = -42; dyn->range = -9; dyn->q = 1.6f;
    auto presence = p->addBand (3200, 3.5f, eq::Bell);
    presence->dynamic = true; presence->range = 5; presence->threshold = -48; presence->q = 1.2f;
    p->addBand (10500, 2.5f, eq::HighShelf);

    EqEditor editor (*p);
    editor.selectBand (dyn);
    juce::Random random (7);
    juce::AudioBuffer<float> buffer (p->getTotalNumInputChannels(), 512);
    juce::MidiBuffer midi;
    float brown = 0;
    double phase = 0;
    for (int frame = 0; frame < 20; ++frame)
    {
        for (int n = 0; n < 4; ++n)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float white = random.nextFloat() * 2.0f - 1.0f;
                brown = 0.98f * brown + 0.02f * white;
                phase += juce::MathConstants<double>::twoPi * 520.0 / sr;
                const float v = brown * 0.9f + white * 0.03f + 0.08f * (float) std::sin (phase);
                buffer.setSample (0, i, v);
                buffer.setSample (1, i, v);
            }
            p->processBlock (buffer, midi);
        }
        editor.refreshNow();
    }
    shot (editor, "bandas");
    editor.setSize (880, 544);
    shot (editor, "minimo");
    CHECK (p->uiWidth == 880);
    editor.setSize (1650, 1020);
    shot (editor, "grande");
    editor.selectBand (low);
    editor.setSize (1100, 680);
    shot (editor, "corte");

    // Borrar la banda seleccionada desde fuera no debe dejar punteros colgando.
    p->removeBand (low);
    editor.refreshNow();
    while (! p->getBands()->empty()) p->removeBand (p->getBands()->front());
    editor.refreshNow();
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    testFilters();
    testDynamics (false);
    testDynamics (true);
    testLinearPhase();
    testState();
    testEditor();
    std::printf (failures == 0 ? "TODAS LAS PRUEBAS PASARON\n" : "%d pruebas fallaron\n", failures);
    return failures == 0 ? 0 : 1;
}
