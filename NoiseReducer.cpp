#include "NoiseReducer.h"

void NoiseReducer::prepare (double sampleRate, int blockSize, int maxBlock)
{
    rate = sampleRate > 0 ? sampleRate : 48000.0;
    convert = std::abs (rate - 48000.0) > 0.5;

    frameIn.assign ((size_t) kFrame, 0.0f);
    frameOut.assign ((size_t) kFrame, 0.0f);
    dryDelay.assign ((size_t) (kModelDelay + kFrame), 0.0f);
    wet.assign ((size_t) maxBlock, 0.0f);

    if (convert)
    {
        up.prepare (rate, 48000.0, maxBlock);
        down.prepare (48000.0, rate, kFrame);
        at48.assign ((size_t) up.maxOutput (maxBlock) + 8, 0.0f);
        back.assign ((size_t) down.maxOutput (kFrame) + 8, 0.0f);
    }

    // Avance à garder dans la file pour ne jamais manquer d'échantillons : rien si les blocs du
    // pilote tombent juste (480 à 48 kHz, le cas habituel sous Windows), une trame sinon.
    const int frameHere = (int) std::ceil (kFrame * rate / 48000.0);
    prime = (! convert && blockSize > 0 && blockSize % kFrame == 0) ? 0 : frameHere + 4;
    fifo.assign ((size_t) (maxBlock + 4 * frameHere + prime + 64), 0.0f);

    mixStep = (float) (1.0 / (0.03 * rate));
    mix = 0.0f;
    running = false;
    restart();
}

double NoiseReducer::latencyMs() const noexcept
{
    double ms = 1000.0 * kModelDelay / 48000.0 + 1000.0 * prime / rate;
    if (convert) ms += 1000.0 * up.latency() / rate + 1000.0 * down.latency() / 48000.0;
    return ms;
}

void NoiseReducer::restart() noexcept
{
    net.reset();
    if (convert) { up.reset(); down.reset(); }
    std::fill (dryDelay.begin(), dryDelay.end(), 0.0f);
    std::fill (fifo.begin(), fifo.end(), 0.0f);
    dryPos = 0;
    frameFill = 0;
    fifoRead = 0;
    fifoCount = prime;
    warmup = (int) (rate * latencyMs() / 1000.0) + 1;
}

void NoiseReducer::forget() noexcept
{
    const bool on = enabled.load (std::memory_order_relaxed) && net.isReady();
    if (on || running) restart();
    // Déjà en place à la reprise : pas de fondu depuis la voix brute
    running = on;
    mix = on ? 1.0f : 0.0f;
    warmup = 0;
}

void NoiseReducer::push (const float* x, int n) noexcept
{
    const int size = (int) fifo.size();
    for (int i = 0; i < n && fifoCount < size; ++i)
    {
        int w = fifoRead + fifoCount;
        if (w >= size) w -= size;
        fifo[(size_t) w] = x[i];
        ++fifoCount;
    }
}

void NoiseReducer::runFrame() noexcept
{
    net.process (frameIn.data(), frameOut.data());

    // « Douce » : on garde un peu du son d'origine, aligné sur la sortie du modèle
    const float s = std::min (1.0f, std::max (0.0f, strength.load (std::memory_order_relaxed)));
    const float target = s >= 0.999f ? 0.0f : std::pow (10.0f, -(12.0f + 38.0f * s) / 20.0f);
    const int size = (int) dryDelay.size();
    for (int i = 0; i < kFrame; ++i)
    {
        keep += (target - keep) * 0.002f;
        int r = dryPos - kModelDelay;
        if (r < 0) r += size;
        dryDelay[(size_t) dryPos] = frameIn[(size_t) i];
        const float dry = dryDelay[(size_t) r];
        if (++dryPos >= size) dryPos = 0;
        const float clean = frameOut[(size_t) i];
        frameOut[(size_t) i] = clean + (dry - clean) * keep;
    }

    if (convert)
    {
        const int m = down.process (frameOut.data(), kFrame, back.data(), (int) back.size());
        push (back.data(), m);
    }
    else
        push (frameOut.data(), kFrame);
}

void NoiseReducer::process (float* x, int n) noexcept
{
    const bool on = enabled.load (std::memory_order_relaxed) && net.isReady();
    if (! on && mix <= 0.0f)
    {
        running = false;                 // coupée : le son passe tel quel, sans calcul
        return;
    }
    if (! running)
    {
        restart();
        running = true;
    }

    const float* src = x;
    int m = n;
    if (convert)
    {
        m = up.process (x, n, at48.data(), (int) at48.size());
        src = at48.data();
    }
    for (int i = 0; i < m;)
    {
        const int take = std::min (kFrame - frameFill, m - i);
        for (int k = 0; k < take; ++k)                          // un pilote qui délire (NaN, infini) ne doit pas bloquer le modèle
        {
            const float v = src[i + k];
            frameIn[(size_t) (frameFill + k)] = std::abs (v) <= 8.0f ? v : 0.0f;
        }
        frameFill += take;
        i += take;
        if (frameFill == kFrame) { runFrame(); frameFill = 0; }
    }

    const int size = (int) fifo.size();
    for (int i = 0; i < n; ++i)
    {
        float w = 0.0f;
        if (fifoCount > 0)
        {
            w = fifo[(size_t) fifoRead];
            if (++fifoRead >= size) fifoRead = 0;
            --fifoCount;
        }
        wet[(size_t) i] = w;
    }

    for (int i = 0; i < n; ++i)
    {
        if (warmup > 0) --warmup;
        else mix = on ? std::min (1.0f, mix + mixStep) : std::max (0.0f, mix - mixStep);
        x[i] = mix >= 1.0f ? wet[(size_t) i] : x[i] + (wet[(size_t) i] - x[i]) * mix;
    }
    if (! on && warmup > 0) { mix = 0.0f; warmup = 0; }
}
