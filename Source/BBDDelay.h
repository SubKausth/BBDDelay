#pragma once

// =============================================================================
//  BBDDelay.h  -  Motor DSP de um delay "Bucket-Brigade Device" (BBD)
//
//  Sem dependencia do JUCE (C++17 puro), para poder ser testado isoladamente.
//
//  Como o BBD real funciona (e como isso e imitado aqui):
//    * Uma cadeia de N "baldes" (capacitores) passa amostras de mao em mao a
//      cada pulso de clock.  Com N estagios e clock fclk:
//             atraso = (N / 2) / fclk          (cada amostra ocupa 2 estagios)
//      -> o tempo de delay e definido pela FREQUENCIA DO CLOCK, nao por um
//         buffer de tamanho variavel.  Aqui o clock e simulado de verdade: a
//         linha so avanca nos "ticks" do clock.
//    * A taxa de amostragem interna e fclk, entao um filtro anti-alias na
//      entrada e um filtro de reconstrucao na saida acompanham o clock.
//      Delays longos = clock baixo = som mais escuro (timbre quente).
//    * Mexer no tempo muda o clock em tempo real -> variacao de afinacao.
//    * Feedback alto + saturacao -> auto-oscilacao.
//    * Tempos curtos + modulacao do clock -> chorus / flanger / vibrato.
// =============================================================================

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bbd
{
constexpr double kPi = 3.14159265358979323846;

constexpr float kMaxBandwidthHz = 14000.0f;   // limite de banda do filtro em clocks altos
constexpr float kMinClockHz     = 3400.0f;    // clock minimo  -> atraso maximo
constexpr float kMaxClockHz     = 200000.0f;  // clock maximo  -> atraso minimo
constexpr float kModDepthMs     = 4.0f;       // modulacao maxima (+/- ms) com depth = 100 %

inline float flushDenormal (float v) noexcept
{
    return std::fabs (v) < 1.0e-20f ? 0.0f : v;
}

inline float dbToGain (float db) noexcept
{
    return std::pow (10.0f, db * 0.05f);
}

// -----------------------------------------------------------------------------
//  Suavizador de parametros (one-pole)
// -----------------------------------------------------------------------------
struct Smoother
{
    void setTime (double sampleRate, double seconds) noexcept
    {
        coef = (float) (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
    }
    void snap (float v) noexcept { cur = target = v; }
    float next() noexcept
    {
        cur += (target - cur) * coef;
        return cur;
    }

    float cur = 0.0f, target = 0.0f, coef = 1.0f;
};

// -----------------------------------------------------------------------------
//  Filtro passa-baixa de 2 polos (SVF TPT) - estavel com cutoff modulado
// -----------------------------------------------------------------------------
struct SvfLowpass
{
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    // g = tan(pi * fc / fs),  k = 1 / Q
    inline float process (float x, float g, float k) noexcept
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = flushDenormal (2.0f * v1 - ic1);
        ic2 = flushDenormal (2.0f * v2 - ic2);
        return v2;
    }

    float ic1 = 0.0f, ic2 = 0.0f;
};

// Butterworth de 4a ordem (24 dB/oitava): dois SVFs com Q = 0.5412 e 1.3066
struct Lowpass4
{
    void reset() noexcept { s1.reset(); s2.reset(); }

    inline float process (float x, float g) noexcept
    {
        return s2.process (s1.process (x, g, 1.84776f), g, 0.76537f);
    }

    SvfLowpass s1, s2;
};

// -----------------------------------------------------------------------------
//  BBDLine - uma cadeia BBD com clock variavel
// -----------------------------------------------------------------------------
class BBDLine
{
public:
    static constexpr int kMaxStages = 4096;

    void prepare (double sampleRate, uint32_t noiseSeed)
    {
        fs  = sampleRate;
        rng = noiseSeed != 0 ? noiseSeed : 1u;
        ring.assign ((size_t) kMaxStages / 2, 0.0f);
        setStages (kMaxStages);
    }

    // Troca o numero de estagios (limpa a linha)
    void setStages (int numStages)
    {
        stages = std::clamp (numStages, 64, kMaxStages);
        // O interpolador de saida acrescenta 1 tick de atraso; o anel tem
        // (N/2 - 1) posicoes para que o atraso total seja exatamente N/2 ticks.
        len = stages / 2 - 1;
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        pos   = 0;
        phase = 0.0;
        xPrev = yPrev = yCur = 0.0f;
        antiAlias.reset();
        reconstruct.reset();
    }

    // Processa uma amostra do host.  fclk = frequencia do clock do BBD em Hz.
    inline float process (float in, float fclk, float noiseAmp) noexcept
    {
        // Filtro anti-alias: a banda util do BBD e ~ fclk/2 (aqui 0.4 * fclk).
        const float fc = std::min ({ 0.4f * fclk, kMaxBandwidthHz, 0.45f * (float) fs });
        const float g  = std::tan ((float) (kPi * (double) fc / fs));

        const float x = antiAlias.process (in, g);

        // Ticks do clock que caem dentro desta amostra do host
        const double rate = (double) fclk / fs;          // ticks por amostra
        float tau         = (float) ((1.0 - phase) / rate);  // instante do 1o tick (0..1)
        const float step  = (float) (1.0 / rate);

        phase += rate;
        while (phase >= 1.0)
        {
            phase -= 1.0;

            // Entrada amostrada no instante exato do tick (interpolacao linear)
            const float t  = std::min (tau, 1.0f);
            const float xi = xPrev + (x - xPrev) * t;
            tau += step;

            // Um passo da "fila de baldes": sai o mais antigo, entra o novo
            const float oldest = ring[(size_t) pos];
            ring[(size_t) pos] = xi;
            if (++pos >= len)
                pos = 0;

            yPrev = yCur;
            yCur  = oldest;
        }
        xPrev = x;

        // Saida reconstruida entre os dois ultimos ticks (phase = fracao decorrida)
        float y = yPrev + (yCur - yPrev) * (float) phase;

        // Ruido de fundo do BBD (filtrado junto com o sinal)
        y += noiseAmp * nextNoise();

        return reconstruct.process (y, g);
    }

private:
    inline float nextNoise() noexcept
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return (float) (int32_t) rng * (1.0f / 2147483648.0f);
    }

    double fs = 44100.0;
    int stages = kMaxStages;
    int len = kMaxStages / 2 - 1;
    int pos = 0;
    double phase = 0.0;
    float xPrev = 0.0f, yPrev = 0.0f, yCur = 0.0f;
    uint32_t rng = 1u;
    std::vector<float> ring;
    Lowpass4 antiAlias, reconstruct;
};

// -----------------------------------------------------------------------------
//  Parametros
// -----------------------------------------------------------------------------
struct Params
{
    float timeMs   = 250.0f;  // tempo de delay (ms)
    float feedback = 0.4f;    // 0 .. 1.1  (acima de ~1.0 auto-oscila)
    float toneHz   = 4500.0f; // filtro no caminho do feedback
    float drive    = 0.2f;    // 0 .. 1   saturacao na entrada do BBD
    float noise    = 0.2f;    // 0 .. 1   ruido do BBD
    float modRate  = 0.6f;    // Hz
    float modDepth = 0.25f;   // 0 .. 1
    float width    = 0.5f;    // 0 .. 1   defasagem do LFO entre L e R
    float mix      = 0.35f;   // 0 .. 1   (curva de potencia constante)
    float outputDb = 0.0f;    // ganho de saida
    int   stages   = 4096;    // 1024, 2048 ou 4096
    bool  pingPong = false;
};

// -----------------------------------------------------------------------------
//  DelayEngine - estereo (ou mono), com feedback, modulacao e ping-pong
// -----------------------------------------------------------------------------
class DelayEngine
{
public:
    static float minDelayMs (int stages) noexcept { return 1000.0f * 0.5f * (float) stages / kMaxClockHz; }
    static float maxDelayMs (int stages) noexcept { return 1000.0f * 0.5f * (float) stages / kMinClockHz; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        channels[0].line.prepare (fs, 0x1234abcdu);
        channels[1].line.prepare (fs, 0x9e3779b9u);

        timeSm.setTime (fs, 0.12);   // o "knob" de tempo demora um pouco: da o glide de afinacao
        for (Smoother* s : { &fbSm, &mixSm, &driveSm, &noiseSm, &depthSm, &gainSm, &toneSm })
            s->setTime (fs, 0.02);

        initialised = false;
        stages = BBDLine::kMaxStages;
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
        {
            c.line.reset();
            c.fbOut = c.lp = c.dcX = c.dcY = 0.0f;
        }
        lfoPhase = 0.0;
    }

    void setParams (const Params& p)
    {
        const int newStages = (p.stages <= 1024) ? 1024 : (p.stages <= 2048 ? 2048 : 4096);
        const float toneCoef = 1.0f - std::exp (-2.0f * (float) kPi * p.toneHz / (float) fs);

        if (! initialised)
        {
            timeSm.snap (p.timeMs);
            fbSm.snap (p.feedback);
            mixSm.snap (p.mix);
            driveSm.snap (p.drive);
            noiseSm.snap (p.noise);
            depthSm.snap (p.modDepth);
            gainSm.snap (dbToGain (p.outputDb));
            toneSm.snap (toneCoef);
            stages = newStages;
            for (auto& c : channels)
                c.line.setStages (stages);
            initialised = true;
        }

        if (newStages != stages)
        {
            stages = newStages;
            for (auto& c : channels)
                c.line.setStages (stages);
        }

        timeSm.target  = p.timeMs;
        fbSm.target    = p.feedback;
        mixSm.target   = p.mix;
        driveSm.target = p.drive;
        noiseSm.target = p.noise;
        depthSm.target = p.modDepth;
        gainSm.target  = dbToGain (p.outputDb);
        toneSm.target  = toneCoef;
        modRate  = p.modRate;
        width    = p.width;
        pingPong = p.pingPong;
    }

    // Pode ser chamado in-place (in == out).
    void process (const float* const* in, float* const* out, int numChannels, int numSamples) noexcept
    {
        const int nCh = std::min (numChannels, 2);
        if (nCh <= 0)
            return;

        const bool pp          = pingPong && nCh == 2;
        const float halfStages = 0.5f * (float) stages;
        const float minMs      = minDelayMs (stages);
        const float maxMs      = maxDelayMs (stages);
        const double lfoInc    = (double) modRate / fs;

        for (int i = 0; i < numSamples; ++i)
        {
            const float fb    = fbSm.next();
            const float mix   = mixSm.next();
            const float drv   = driveSm.next();
            const float nz    = noiseSm.next() * 0.002f;      // ~ -54 dBFS no maximo
            const float depth = depthSm.next();
            const float gain  = gainSm.next();
            const float tone  = toneSm.next();
            const float T     = timeSm.next();

            // Saturador de entrada: g < 1 quase linear, g alto = overdrive
            const float gD     = 0.5f + 4.5f * drv;
            const float makeup = std::sqrt (std::max (gD, 1.0f));

            const float lfo[2] = { (float) std::sin (2.0 * kPi * lfoPhase),
                                   (float) std::sin (2.0 * kPi * (lfoPhase + 0.5 * (double) width)) };
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0)
                lfoPhase -= 1.0;

            // Entradas + feedback (ping-pong cruza L <-> R)
            const float in0 = in[0][i];
            const float in1 = nCh > 1 ? in[1][i] : in0;
            float x[2];
            if (pp)
            {
                x[0] = 0.5f * (in0 + in1) + channels[1].fbOut;
                x[1] = channels[0].fbOut;
            }
            else
            {
                x[0] = in0 + channels[0].fbOut;
                x[1] = in1 + channels[1].fbOut;
            }

            const float dry[2] = { in0, in1 };
            const float dryGain = std::cos ((float) (0.5 * kPi) * mix);
            const float wetGain = std::sin ((float) (0.5 * kPi) * mix);

            for (int c = 0; c < nCh; ++c)
            {
                Channel& ch = channels[c];

                const float driven = std::tanh (gD * x[c]) / gD * makeup;

                // O tempo vira frequencia de clock:  fclk = (N/2) / T
                const float tms  = std::clamp (T + depth * kModDepthMs * lfo[c], minMs, maxMs);
                const float fclk = halfStages * 1000.0f / tms;

                const float wet = ch.line.process (driven, fclk, nz);

                // Caminho de feedback: tom -> bloqueio de DC -> saturacao suave
                ch.lp += tone * (wet - ch.lp);
                ch.lp  = flushDenormal (ch.lp);
                const float dc = ch.lp - ch.dcX + 0.995f * ch.dcY;
                ch.dcX = ch.lp;
                ch.dcY = flushDenormal (dc);
                ch.fbOut = fb * (std::tanh (0.7f * ch.dcY) / 0.7f);

                out[c][i] = (dry[c] * dryGain + wet * wetGain) * gain;
            }
        }
    }

private:
    struct Channel
    {
        BBDLine line;
        float fbOut = 0.0f, lp = 0.0f, dcX = 0.0f, dcY = 0.0f;
    };

    double fs = 44100.0;
    Channel channels[2];
    Smoother timeSm, fbSm, mixSm, driveSm, noiseSm, depthSm, gainSm, toneSm;
    double lfoPhase = 0.0;
    float modRate = 0.6f, width = 0.5f;
    bool pingPong = false;
    bool initialised = false;
    int stages = BBDLine::kMaxStages;
};

} // namespace bbd
