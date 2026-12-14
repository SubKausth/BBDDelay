// Testes do motor DSP (sem JUCE):
//   g++ -O2 -std=c++17 Tests/dsp_test.cpp -o dsp_test && ./dsp_test
#include "../Source/BBDDelay.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

static int failures = 0;

static void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? "OK  " : "FALHA", what);
    if (! ok)
        ++failures;
}

static bbd::Params cleanParams()
{
    bbd::Params p;
    p.timeMs = 100.0f;
    p.feedback = 0.0f;
    p.toneHz = 12000.0f;
    p.drive = 0.0f;
    p.noise = 0.0f;
    p.modRate = 0.5f;
    p.modDepth = 0.0f;
    p.width = 0.0f;
    p.mix = 1.0f;       // 100 % wet
    p.outputDb = 0.0f;
    p.stages = 4096;
    p.pingPong = false;
    return p;
}

// Processa um sinal mono (canal L; R recebe o mesmo) e devolve o canal L
static std::vector<float> run (const bbd::Params& p, const std::vector<float>& input, double fs)
{
    bbd::DelayEngine eng;
    eng.prepare (fs);
    eng.setParams (p);

    std::vector<float> l (input), r (input);
    const int block = 512;
    for (size_t pos = 0; pos < input.size(); pos += block)
    {
        const int n = (int) std::min<size_t> (block, input.size() - pos);
        float* ptrs[2] = { l.data() + pos, r.data() + pos };
        eng.process (ptrs, ptrs, 2, n);
    }
    return l;
}

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b; ++i)
        s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (b - a));
}

static size_t peakIndex (const std::vector<float>& v, size_t a, size_t b)
{
    size_t best = a;
    for (size_t i = a; i < b; ++i)
        if (std::fabs (v[i]) > std::fabs (v[best]))
            best = i;
    return best;
}

int main()
{
    const double fs = 48000.0;

    // -------------------------------------------------------------------------
    std::printf ("1) Tempo de delay (impulso, 100 ms, 4096 estagios)\n");
    {
        const size_t n = (size_t) (fs * 0.4);
        std::vector<float> in (n, 0.0f);
        in[100] = 0.5f;
        auto out = run (cleanParams(), in, fs);
        const size_t pk = peakIndex (out, 0, n);
        const double ms = 1000.0 * (double) ((long) pk - 100) / fs;
        std::printf ("     eco medido em %.2f ms\n", ms);
        check (std::fabs (ms - 100.0) < 1.5, "eco a 100 ms (+/- 1.5 ms)");
    }

    // -------------------------------------------------------------------------
    std::printf ("2) Tempo de delay em outros chips\n");
    {
        for (int stages : { 1024, 2048 })
        {
            auto p = cleanParams();
            p.stages = stages;
            p.timeMs = 60.0f;
            const size_t n = (size_t) (fs * 0.2);
            std::vector<float> in (n, 0.0f);
            in[100] = 0.5f;
            auto out = run (p, in, fs);
            const double ms = 1000.0 * (double) ((long) peakIndex (out, 0, n) - 100) / fs;
            std::printf ("     %d estagios: eco em %.2f ms\n", stages, ms);
            check (std::fabs (ms - 60.0) < 1.5, "eco a 60 ms (+/- 1.5 ms)");
        }
    }

    // -------------------------------------------------------------------------
    std::printf ("3) Feedback: cada repeticao e menor que a anterior\n");
    {
        auto p = cleanParams();
        p.feedback = 0.5f;
        const size_t n = (size_t) (fs * 0.5);
        std::vector<float> in (n, 0.0f);
        in[100] = 0.5f;
        auto out = run (p, in, fs);
        const size_t T = (size_t) (fs * 0.1);
        const size_t w = 200;
        const double a1 = std::fabs (out[peakIndex (out, 100 + T - w, 100 + T + w)]);
        const double a2 = std::fabs (out[peakIndex (out, 100 + 2 * T - w, 100 + 2 * T + w)]);
        std::printf ("     eco1 = %.4f, eco2 = %.4f, razao = %.3f\n", a1, a2, a2 / a1);
        check (a2 / a1 < 0.5 && a2 / a1 > 0.15, "razao eco2/eco1 entre 0.15 e 0.5 (feedback 0.5 + perdas de agudos)");
    }

    // -------------------------------------------------------------------------
    std::printf ("4) Banda acompanha o clock (delay longo = mais escuro)\n");
    {
        auto gainAt = [&] (float freq, float timeMs)
        {
            auto p = cleanParams();
            p.timeMs = timeMs;
            const size_t n = (size_t) (fs * 2.0);
            std::vector<float> in (n);
            for (size_t i = 0; i < n; ++i)
                in[i] = 0.3f * (float) std::sin (2.0 * bbd::kPi * freq * (double) i / fs);
            auto out = run (p, in, fs);
            return 20.0 * std::log10 (rms (out, n - 24000, n) / rms (in, n - 24000, n));
        };

        const double g1 = gainAt (1000.0f, 100.0f);
        const double g2 = gainAt (4000.0f, 100.0f);
        const double g3 = gainAt (4000.0f, 500.0f);
        std::printf ("     1 kHz @ 100 ms: %+.2f dB | 4 kHz @ 100 ms: %+.2f dB | 4 kHz @ 500 ms: %+.2f dB\n", g1, g2, g3);
        check (std::fabs (g1) < 1.5, "1 kHz passa quase sem perda @ 100 ms");
        check (g3 < g2 - 20.0, "4 kHz @ 500 ms bem mais atenuado que @ 100 ms");
    }

    // -------------------------------------------------------------------------
    std::printf ("5) Qualidade de sinal (relacao sinal/erro de um seno de 1 kHz)\n");
    {
        auto p = cleanParams();
        const size_t n = (size_t) (fs * 2.0);
        std::vector<float> in (n);
        for (size_t i = 0; i < n; ++i)
            in[i] = 0.3f * (float) std::sin (2.0 * bbd::kPi * 1000.0 * (double) i / fs);
        auto out = run (p, in, fs);

        // Ajuste por minimos quadrados de A*sin + B*cos em 1 s (1000 ciclos inteiros)
        const size_t a = n - 48000;
        double sS = 0, sC = 0;
        for (size_t i = a; i < n; ++i)
        {
            const double ph = 2.0 * bbd::kPi * 1000.0 * (double) i / fs;
            sS += out[i] * std::sin (ph);
            sC += out[i] * std::cos (ph);
        }
        sS *= 2.0 / 48000.0;
        sC *= 2.0 / 48000.0;
        double err = 0, sig = 0;
        for (size_t i = a; i < n; ++i)
        {
            const double ph = 2.0 * bbd::kPi * 1000.0 * (double) i / fs;
            const double fit = sS * std::sin (ph) + sC * std::cos (ph);
            err += (out[i] - fit) * (out[i] - fit);
            sig += fit * fit;
        }
        const double snr = 10.0 * std::log10 (sig / err);
        std::printf ("     sinal/erro = %.1f dB\n", snr);
        check (snr > 45.0, "sinal/erro > 45 dB (sem ruido ativado)");
    }

    // -------------------------------------------------------------------------
    std::printf ("6) Auto-oscilacao estavel (feedback 110 %%)\n");
    {
        auto p = cleanParams();
        p.feedback = 1.1f;
        p.mix = 0.5f;
        p.drive = 0.4f;
        p.timeMs = 80.0f;
        const size_t n = (size_t) (fs * 30.0);
        std::vector<float> in (n, 0.0f);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> d (-0.3f, 0.3f);
        for (size_t i = 0; i < (size_t) (fs * 0.1); ++i)
            in[i] = d (rng);
        auto out = run (p, in, fs);

        bool finite = true;
        float peak = 0.0f;
        for (float v : out)
        {
            if (! std::isfinite (v))
                finite = false;
            peak = std::max (peak, std::fabs (v));
        }
        const double tail = rms (out, n - 48000, n);
        std::printf ("     pico = %.3f, RMS nos ultimos 1 s = %.3f\n", peak, tail);
        check (finite, "nenhum NaN/Inf");
        check (peak < 4.0f, "saida limitada (pico < 4)");
        check (tail > 0.01, "mantem oscilacao depois de a entrada parar");
    }

    // -------------------------------------------------------------------------
    std::printf ("7) Feedback 0 %% nao deixa cauda\n");
    {
        auto p = cleanParams();
        p.mix = 0.5f;
        const size_t n = (size_t) (fs * 1.0);
        std::vector<float> in (n, 0.0f);
        for (size_t i = 0; i < 4800; ++i)
            in[i] = 0.3f * (float) std::sin (2.0 * bbd::kPi * 440.0 * (double) i / fs);
        auto out = run (p, in, fs);
        const double tail = rms (out, n - 24000, n);
        check (tail < 1.0e-4, "silencio depois do unico eco");
    }

    // -------------------------------------------------------------------------
    std::printf ("8) Ping-pong alterna L e R\n");
    {
        auto p = cleanParams();
        p.mix = 1.0f;
        p.feedback = 0.8f;
        p.pingPong = true;
        p.timeMs = 100.0f;
        bbd::DelayEngine eng;
        eng.prepare (fs);
        eng.setParams (p);
        const int n = (int) (fs * 0.5);
        std::vector<float> l (n, 0.0f), r (n, 0.0f);
        l[100] = r[100] = 0.5f;
        float* ptrs[2] = { l.data(), r.data() };
        eng.process (ptrs, ptrs, 2, n);
        const int T = (int) (fs * 0.1);
        auto peakAbs = [&] (const std::vector<float>& v, int centre)
        {
            float m = 0.0f;
            for (int i = centre - 300; i < centre + 300; ++i)
                m = std::max (m, std::fabs (v[(size_t) i]));
            return m;
        };
        const float l1 = peakAbs (l, 100 + T), r1 = peakAbs (r, 100 + T);
        const float l2 = peakAbs (l, 100 + 2 * T), r2 = peakAbs (r, 100 + 2 * T);
        std::printf ("     eco1: L=%.3f R=%.3f | eco2: L=%.3f R=%.3f\n", l1, r1, l2, r2);
        check (l1 > 0.1f && r1 < 0.01f, "1o eco so no L");
        check (r2 > 0.05f && l2 < 0.01f, "2o eco so no R");
    }

    // -------------------------------------------------------------------------
    std::printf ("9) Desempenho (pior caso: 10 ms, clock maximo, modulacao ligada)\n");
    {
        auto p = cleanParams();
        p.timeMs = 10.0f;
        p.modDepth = 1.0f;
        p.feedback = 0.5f;
        p.mix = 0.5f;
        bbd::DelayEngine eng;
        eng.prepare (fs);
        eng.setParams (p);
        const int n = (int) (fs * 20.0);
        std::vector<float> l (n, 0.1f), r (n, 0.1f);
        auto t0 = std::chrono::steady_clock::now();
        for (int pos = 0; pos < n; pos += 512)
        {
            float* ptrs[2] = { l.data() + pos, r.data() + pos };
            eng.process (ptrs, ptrs, 2, std::min (512, n - pos));
        }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("     20 s de audio estereo em %.3f s  (%.0fx tempo real, ~%.2f %% de 1 nucleo)\n",
                     sec, 20.0 / sec, 100.0 * sec / 20.0);
        check (sec < 10.0, "bem mais rapido que tempo real");
    }

    std::printf ("\n%s\n", failures == 0 ? "TODOS OS TESTES PASSARAM" : "HA TESTES FALHANDO");
    return failures == 0 ? 0 : 1;
}
