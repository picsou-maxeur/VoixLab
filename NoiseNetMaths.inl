// Les calculs de NoiseNet. Ce fichier est inclus deux fois par NoiseNet.cpp, dans deux espaces de noms :
// une fois en SSE2 (4 nombres à la fois), une fois avec NOISENET_AVX2 (8 nombres à la fois + FMA).

#if NOISENET_AVX2
using Vec = __m256;
constexpr int kVec = 8;
static inline Vec  load  (const float* p) noexcept               { return _mm256_loadu_ps (p); }
static inline void store (float* p, Vec v) noexcept              { _mm256_storeu_ps (p, v); }
static inline Vec  all   (float x) noexcept                      { return _mm256_set1_ps (x); }
static inline Vec  add   (Vec a, Vec b) noexcept                 { return _mm256_add_ps (a, b); }
static inline Vec  sub   (Vec a, Vec b) noexcept                 { return _mm256_sub_ps (a, b); }
static inline Vec  mul   (Vec a, Vec b) noexcept                 { return _mm256_mul_ps (a, b); }
static inline Vec  div   (Vec a, Vec b) noexcept                 { return _mm256_div_ps (a, b); }
static inline Vec  most  (Vec a, Vec b) noexcept                 { return _mm256_max_ps (a, b); }
static inline Vec  least (Vec a, Vec b) noexcept                 { return _mm256_min_ps (a, b); }
static inline Vec  madd  (Vec a, Vec b, Vec c) noexcept          { return _mm256_fmadd_ps (a, b, c); }      // a·b + c
static inline float sum  (Vec v) noexcept
{
    const __m128 h = _mm_add_ps (_mm256_castps256_ps128 (v), _mm256_extractf128_ps (v, 1));
    const __m128 d = _mm_add_ps (h, _mm_movehl_ps (h, h));
    return _mm_cvtss_f32 (_mm_add_ss (d, _mm_shuffle_ps (d, d, 1)));
}
#else
using Vec = __m128;
constexpr int kVec = 4;
static inline Vec  load  (const float* p) noexcept               { return _mm_loadu_ps (p); }
static inline void store (float* p, Vec v) noexcept              { _mm_storeu_ps (p, v); }
static inline Vec  all   (float x) noexcept                      { return _mm_set1_ps (x); }
static inline Vec  add   (Vec a, Vec b) noexcept                 { return _mm_add_ps (a, b); }
static inline Vec  sub   (Vec a, Vec b) noexcept                 { return _mm_sub_ps (a, b); }
static inline Vec  mul   (Vec a, Vec b) noexcept                 { return _mm_mul_ps (a, b); }
static inline Vec  div   (Vec a, Vec b) noexcept                 { return _mm_div_ps (a, b); }
static inline Vec  most  (Vec a, Vec b) noexcept                 { return _mm_max_ps (a, b); }
static inline Vec  least (Vec a, Vec b) noexcept                 { return _mm_min_ps (a, b); }
static inline Vec  madd  (Vec a, Vec b, Vec c) noexcept          { return _mm_add_ps (_mm_mul_ps (a, b), c); }
static inline float sum  (Vec v) noexcept
{
    const __m128 d = _mm_add_ps (v, _mm_movehl_ps (v, v));
    return _mm_cvtss_f32 (_mm_add_ss (d, _mm_shuffle_ps (d, d, 1)));
}
#endif

//==============================================================================
// Produits de matrices : tout le poids du calcul est ici.
//
// Les matrices sont rangées par panneaux de 16 sorties (voir convert.py). Chaque noyau garde
// 12 vecteurs en cours, ce qui remplit le processeur sans attendre le résultat précédent.

/** Lignes traitées d'un coup sur un panneau, et panneaux traités d'un coup sur une ligne. */
constexpr int kRows = kVec == 8 ? 6 : 3, kPanels = kRows;

/** kRows lignes × 1 panneau de 16 sorties. */
static inline void manyRows (const float* w, const float* b, int in, const float* x, int xs, float* y, int ys, Vec floor) noexcept
{
#if NOISENET_AVX2
    Vec a0 = load (b), a1 = load (b + 8);
    Vec a2 = a0, a3 = a1, a4 = a0, a5 = a1, a6 = a0, a7 = a1, a8 = a0, a9 = a1, a10 = a0, a11 = a1;
    const float *x0 = x, *x1 = x + xs, *x2 = x1 + xs, *x3 = x2 + xs, *x4 = x3 + xs, *x5 = x4 + xs;
    for (int i = 0; i < in; ++i, w += 16)
    {
        const Vec p = load (w), q = load (w + 8);
        Vec v = all (x0[i]);  a0 = madd (v, p, a0);   a1 = madd (v, q, a1);
        v = all (x1[i]);      a2 = madd (v, p, a2);   a3 = madd (v, q, a3);
        v = all (x2[i]);      a4 = madd (v, p, a4);   a5 = madd (v, q, a5);
        v = all (x3[i]);      a6 = madd (v, p, a6);   a7 = madd (v, q, a7);
        v = all (x4[i]);      a8 = madd (v, p, a8);   a9 = madd (v, q, a9);
        v = all (x5[i]);      a10 = madd (v, p, a10); a11 = madd (v, q, a11);
    }
    store (y, most (a0, floor));          store (y + 8, most (a1, floor));           y += ys;
    store (y, most (a2, floor));          store (y + 8, most (a3, floor));           y += ys;
    store (y, most (a4, floor));          store (y + 8, most (a5, floor));           y += ys;
    store (y, most (a6, floor));          store (y + 8, most (a7, floor));           y += ys;
    store (y, most (a8, floor));          store (y + 8, most (a9, floor));           y += ys;
    store (y, most (a10, floor));         store (y + 8, most (a11, floor));
#else
    Vec a0 = load (b), a1 = load (b + 4), a2 = load (b + 8), a3 = load (b + 12);
    Vec a4 = a0, a5 = a1, a6 = a2, a7 = a3, a8 = a0, a9 = a1, a10 = a2, a11 = a3;
    const float *x0 = x, *x1 = x + xs, *x2 = x1 + xs;
    for (int i = 0; i < in; ++i, w += 16)
    {
        Vec v = all (x0[i]);  a0 = madd (v, load (w), a0);  a1 = madd (v, load (w + 4), a1);  a2 = madd (v, load (w + 8), a2);    a3 = madd (v, load (w + 12), a3);
        v = all (x1[i]);      a4 = madd (v, load (w), a4);  a5 = madd (v, load (w + 4), a5);  a6 = madd (v, load (w + 8), a6);    a7 = madd (v, load (w + 12), a7);
        v = all (x2[i]);      a8 = madd (v, load (w), a8);  a9 = madd (v, load (w + 4), a9);  a10 = madd (v, load (w + 8), a10);  a11 = madd (v, load (w + 12), a11);
    }
    store (y, most (a0, floor)); store (y + 4, most (a1, floor)); store (y + 8, most (a2, floor));  store (y + 12, most (a3, floor));  y += ys;
    store (y, most (a4, floor)); store (y + 4, most (a5, floor)); store (y + 8, most (a6, floor));  store (y + 12, most (a7, floor));  y += ys;
    store (y, most (a8, floor)); store (y + 4, most (a9, floor)); store (y + 8, most (a10, floor)); store (y + 12, most (a11, floor));
#endif
}

/** 1 ligne × kPanels panneaux (96 sorties en AVX2, 48 en SSE2). */
static inline void manyPanels (const float* w, const float* b, int in, const float* x, float* y, Vec floor) noexcept
{
    const int size = 16 * in;
#if NOISENET_AVX2
    Vec a0 = load (b), a1 = load (b + 8), a2 = load (b + 16), a3 = load (b + 24), a4 = load (b + 32), a5 = load (b + 40);
    Vec a6 = load (b + 48), a7 = load (b + 56), a8 = load (b + 64), a9 = load (b + 72), a10 = load (b + 80), a11 = load (b + 88);
    const float *w0 = w, *w1 = w0 + size, *w2 = w1 + size, *w3 = w2 + size, *w4 = w3 + size, *w5 = w4 + size;
    for (int i = 0, k = 0; i < in; ++i, k += 16)
    {
        const Vec v = all (x[i]);
        a0 = madd (v, load (w0 + k), a0);   a1 = madd (v, load (w0 + k + 8), a1);
        a2 = madd (v, load (w1 + k), a2);   a3 = madd (v, load (w1 + k + 8), a3);
        a4 = madd (v, load (w2 + k), a4);   a5 = madd (v, load (w2 + k + 8), a5);
        a6 = madd (v, load (w3 + k), a6);   a7 = madd (v, load (w3 + k + 8), a7);
        a8 = madd (v, load (w4 + k), a8);   a9 = madd (v, load (w4 + k + 8), a9);
        a10 = madd (v, load (w5 + k), a10); a11 = madd (v, load (w5 + k + 8), a11);
    }
#else
    Vec a0 = load (b), a1 = load (b + 4), a2 = load (b + 8), a3 = load (b + 12), a4 = load (b + 16), a5 = load (b + 20);
    Vec a6 = load (b + 24), a7 = load (b + 28), a8 = load (b + 32), a9 = load (b + 36), a10 = load (b + 40), a11 = load (b + 44);
    const float *w0 = w, *w1 = w0 + size, *w2 = w1 + size;
    for (int i = 0, k = 0; i < in; ++i, k += 16)
    {
        const Vec v = all (x[i]);
        a0 = madd (v, load (w0 + k), a0);      a1 = madd (v, load (w0 + k + 4), a1);
        a2 = madd (v, load (w0 + k + 8), a2);  a3 = madd (v, load (w0 + k + 12), a3);
        a4 = madd (v, load (w1 + k), a4);      a5 = madd (v, load (w1 + k + 4), a5);
        a6 = madd (v, load (w1 + k + 8), a6);  a7 = madd (v, load (w1 + k + 12), a7);
        a8 = madd (v, load (w2 + k), a8);      a9 = madd (v, load (w2 + k + 4), a9);
        a10 = madd (v, load (w2 + k + 8), a10); a11 = madd (v, load (w2 + k + 12), a11);
    }
#endif
    constexpr int V = kVec;
    store (y, most (a0, floor));          store (y + V, most (a1, floor));       store (y + 2 * V, most (a2, floor));   store (y + 3 * V, most (a3, floor));
    store (y + 4 * V, most (a4, floor));  store (y + 5 * V, most (a5, floor));   store (y + 6 * V, most (a6, floor));   store (y + 7 * V, most (a7, floor));
    store (y + 8 * V, most (a8, floor));  store (y + 9 * V, most (a9, floor));   store (y + 10 * V, most (a10, floor)); store (y + 11 * V, most (a11, floor));
}

/** 1 ligne × 1 panneau (les restes). */
static inline void onePanel (const float* w, const float* b, int in, const float* x, float* y, Vec floor) noexcept
{
#if NOISENET_AVX2
    Vec a0 = load (b), a1 = load (b + 8), c0 = all (0.0f), c1 = c0;
    int i = 0;
    for (; i + 1 < in; i += 2, w += 32)                       // deux entrées à la fois : moins d'attente
    {
        const Vec v = all (x[i]), u = all (x[i + 1]);
        a0 = madd (v, load (w), a0);       a1 = madd (v, load (w + 8), a1);
        c0 = madd (u, load (w + 16), c0);  c1 = madd (u, load (w + 24), c1);
    }
    if (i < in) { const Vec v = all (x[i]); a0 = madd (v, load (w), a0); a1 = madd (v, load (w + 8), a1); }
    store (y, most (add (a0, c0), floor));
    store (y + 8, most (add (a1, c1), floor));
#else
    Vec a0 = load (b), a1 = load (b + 4), a2 = load (b + 8), a3 = load (b + 12);
    for (int i = 0; i < in; ++i, w += 16)
    {
        const Vec v = all (x[i]);
        a0 = madd (v, load (w), a0);      a1 = madd (v, load (w + 4), a1);
        a2 = madd (v, load (w + 8), a2);  a3 = madd (v, load (w + 12), a3);
    }
    store (y, most (a0, floor));     store (y + 4, most (a1, floor));
    store (y + 8, most (a2, floor)); store (y + 12, most (a3, floor));
#endif
}

/** y = x · W + b pour `rows` lignes (relu : les négatifs deviennent 0). */
static void run (const Dense& d, const float* x, int xs, float* y, int ys, int rows, bool relu) noexcept
{
    const Vec floor = all (relu ? 0.0f : -3.0e38f);
    const int panels = d.out / 16, size = 16 * d.in;
    int r = 0;
    if (panels > 4)                       // grande matrice : un panneau à la fois, il reste dans le cache
    {
        const int end = rows - rows % kRows;
        for (int p = 0; p < panels; ++p)
            for (r = 0; r < end; r += kRows)
                manyRows (d.w + p * size, d.b + 16 * p, d.in, x + r * xs, xs, y + r * ys + 16 * p, ys, floor);
        r = end;
    }
    else
        for (; r + kRows <= rows; r += kRows)
            for (int p = 0; p < panels; ++p)
                manyRows (d.w + p * size, d.b + 16 * p, d.in, x + r * xs, xs, y + r * ys + 16 * p, ys, floor);

    for (; r < rows; ++r)
    {
        int p = 0;
        for (; p + kPanels <= panels; p += kPanels) manyPanels (d.w + p * size, d.b + 16 * p, d.in, x + r * xs, y + r * ys + 16 * p, floor);
        for (; p < panels; ++p)                     onePanel   (d.w + p * size, d.b + 16 * p, d.in, x + r * xs, y + r * ys + 16 * p, floor);
    }
}

/** Matrice découpée en groupes indépendants. */
static void run (const Grouped& g, const float* x, float* y, bool relu, Scratch& t) noexcept
{
    const Vec floor = all (relu ? 0.0f : -3.0e38f);
    for (int k = 0; k < g.groups; ++k)
    {
        const float* w = g.w + k * (g.in + 1) * g.wide;
        for (int p = 0; p < g.wide / 16; ++p)
            onePanel (w + p * 16 * g.in, w + g.in * g.wide + 16 * p, g.in, x + k * g.in, t.group + 16 * p, floor);
        for (int i = 0; i < g.out; ++i) y[k * g.out + i] = t.group[i];
    }
}

//==============================================================================
/** Tangente hyperbolique (fraction rationnelle, précise à ~1e-7). */
static inline Vec tanhOf (Vec x) noexcept
{
    x = most (all (-7.90531110763549805f), least (all (7.90531110763549805f), x));
    const Vec s = mul (x, x);
    Vec p = madd (s, all (-2.76076847742355e-16f), all (2.00018790482477e-13f));
    p = madd (s, p, all (-8.60467152213735e-11f));
    p = madd (s, p, all (5.12229709037114e-08f));
    p = madd (s, p, all (1.48572235717979e-05f));
    p = madd (s, p, all (6.37261928875436e-04f));
    p = madd (s, p, all (4.89352455891786e-03f));
    Vec q = madd (s, all (1.19825839466702e-06f), all (1.18534705686654e-04f));
    q = madd (s, q, all (2.26843463243900e-03f));
    q = madd (s, q, all (4.89352518554385e-03f));
    return div (mul (x, p), q);
}

static inline Vec sigmoidOf (Vec x) noexcept
{
    const Vec half = all (0.5f);
    return madd (half, tanhOf (mul (half, x)), half);
}

/** Fin d'un pas de GRU : portes r, z et candidat n à partir de l'entrée (x) et du passé (g). h est remplacé. */
static inline void gates (const float* x, const float* g, float* h, int units) noexcept
{
    const Vec one = all (1.0f);
    for (int i = 0; i < units; i += kVec)
    {
        const Vec r = sigmoidOf (add (load (x + i), load (g + i)));
        const Vec z = sigmoidOf (add (load (x + units + i), load (g + units + i)));
        const Vec n = tanhOf (madd (r, load (g + 2 * units + i), load (x + 2 * units + i)));
        store (h + i, madd (z, load (h + i), mul (sub (one, z), n)));
    }
}

/** GRU dans le temps, pour une ou plusieurs positions indépendantes. */
static void run (const Gru& g, const float* x, float* h, int rows, Scratch& t) noexcept
{
    const int units = g.h.in, wide = 3 * units;
    run (g.x, x, g.x.in, t.gx, wide, rows, false);
    run (g.h, h, units, t.gh, wide, rows, false);
    for (int r = 0; r < rows; ++r) gates (t.gx + r * wide, t.gh + r * wide, h + r * units, units);
}

/** Moyenne 0, écart-type 1 sur les canaux, puis échelle apprise ; le résultat est ajouté à y. */
static void addNormalised (const Norm& n, const float* x, float* y, int rows) noexcept
{
    for (int r = 0; r < rows; ++r, x += kCh, y += kCh)
    {
        Vec s = all (0.0f), v = all (0.0f);
        for (int c = 0; c < kCh; c += kVec) s = add (s, load (x + c));
        const Vec mean = all (sum (s) / (float) kCh);
        for (int c = 0; c < kCh; c += kVec) { const Vec d = sub (load (x + c), mean); v = madd (d, d, v); }
        const Vec scale = all (1.0f / std::sqrt (sum (v) / (float) kCh + 1.0e-5f));
        for (int c = 0; c < kCh; c += kVec)
            store (y + c, add (load (y + c), madd (mul (sub (load (x + c), mean), scale), load (n.w + c), load (n.b + c))));
    }
}

/** Un bloc « double chemin » : une GRU le long des fréquences (dans les deux sens), une GRU dans le temps. */
static void run (const DualPath& d, float* x, float* past, int bands, Scratch& t) noexcept
{
    for (int way = 0; way < 2; ++way)
    {
        const Gru& g = way == 0 ? d.up : d.down;
        run (g.x, x, kCh, t.gx, 3 * kCh, bands, false);
        float* h = t.h;
        std::memset (h, 0, sizeof (t.h));
        for (int k = 0; k < bands; ++k)
        {
            const int f = way == 0 ? k : bands - 1 - k;
            run (g.h, h, kCh, t.gh, 3 * kCh, 1, false);
            gates (t.gx + f * 3 * kCh, t.gh, h, kCh);
            float* o = t.both + (2 * f + way) * kCh;
            for (int c = 0; c < kCh; c += kVec) store (o + c, load (h + c));
        }
    }
    run (d.mixBands, t.both, 2 * kCh, t.mixed, kCh, bands, false);
    addNormalised (d.normBands, t.mixed, x, bands);

    run (d.time, x, past, bands, t);
    run (d.mixTime, past, kCh, t.mixed, kCh, bands, false);
    addNormalised (d.normTime, t.mixed, x, bands);
}

//==============================================================================
/** Convolution 1×3 canal par canal : une sortie toutes les `step` bandes, écrite toutes les `every` lignes de y. */
static void depthwise (const float* w, const float* x, int xs, int bands, int step, float* y, int every) noexcept
{
    static const float nothing[kCh] = {};
    for (int f = 0, o = 0; f < bands; f += step, o += every)
    {
        const float* a = f > 0 ? x + (f - 1) * xs : nothing;
        const float* b = x + f * xs;
        const float* c = f + 1 < bands ? x + (f + 1) * xs : nothing;
        for (int i = 0; i < kCh; i += kVec)
        {
            Vec v = mul (load (w + i), load (a + i));
            v = madd (load (w + kCh + i), load (b + i), v);
            v = madd (load (w + 2 * kCh + i), load (c + i), v);
            store (y + o * kCh + i, v);
        }
    }
}

/** Convolution qui réduit le nombre de bandes. */
static void shrink (const Conv& c, const float* x, int xs, int bands, int step, float* y, Scratch& t) noexcept
{
    depthwise (c.w, x, xs, bands, step, t.wide, 1);
    run (c.mix, t.wide, kCh, y, kCh, (bands + step - 1) / step, true);
}

/** x += relu (skip · w + b) */
static void addSkip (const Norm& n, const float* skip, float* x, int bands) noexcept
{
    const Vec zero = all (0.0f);
    for (int f = 0; f < bands; ++f, skip += kCh, x += kCh)
        for (int c = 0; c < kCh; c += kVec)
            store (x + c, add (load (x + c), most (zero, madd (load (skip + c), load (n.w + c), load (n.b + c)))));
}

/** Étage du décodeur : ajoute le raccourci venu de l'encodeur, puis multiplie le nombre de bandes par `times`. */
static void expand (const Up& u, const float* skip, float* x, int bands, int times, float* y, Scratch& t) noexcept
{
    addSkip (u.skip, skip, x, bands);
    for (int k = 0; k < times; ++k) depthwise (u.w[k], x, kCh, bands, 1, t.wide + k * kCh, times);
    run (u.mix, t.wide, kCh, y, kCh, bands * times, true);
}

//==============================================================================
/** Une trame : du spectre normalisé (t.erb, t.spec) au masque (t.mask) et au filtre (t.coefs). */
static void think (const Model& m, State& s, Scratch& t) noexcept
{
    // Encodeur, branche « niveau »
    run (m.erb0, t.erb, 9, t.e0, kCh, kHop, true);
    shrink (m.erb1, t.e0, kCh, 480, 3, t.e1, t);
    shrink (m.erb2, t.e1, kCh, 160, 2, t.e2, t);
    shrink (m.erb3, t.e2, kCh, 80, 2, t.e3, t);
    std::memcpy (t.pathE, t.e3, sizeof (t.e3));
    for (int k = 0; k < 2; ++k) run (m.pathE[k], t.pathE, s.pathE[k], kBandsE, t);

    // Encodeur, branche « phase » (0 à 4,8 kHz). s.c0 garde les 5 dernières trames, en double pour rester d'un bloc.
    float* c0 = s.c0 + s.slot * kCh;
    constexpr int row = 2 * kTaps * kCh;
    run (m.spec0, t.spec, 18, c0, row, kLow, true);
    for (int f = 0; f < kLow; ++f) std::memcpy (c0 + f * row + kTaps * kCh, c0 + f * row, kCh * sizeof (float));
    shrink (m.spec1, c0, row, kLow, 2, t.pathD, t);
    for (int k = 0; k < 2; ++k) run (m.pathD[k], t.pathD, s.pathD[k], kBandsD, t);

    // Résumé de la trame
    run (m.sumE, t.pathE, t.a, true, t);
    run (m.sumD, t.pathD, t.a + 512, true, t);
    run (m.embIn, t.a, t.b, true, t);
    run (m.emb, t.b, s.emb, 1, t);
    run (m.embOut, s.emb, t.summary, true, t);

    // Masque
    run (m.maskIn, t.summary, t.b, true, t);
    run (m.mask1, t.b, s.mask1, 1, t);
    run (m.mask2, s.mask1, s.mask2, 1, t);
    run (m.maskOut, s.mask2, t.a, true, t);
    run (m.maskBands, t.a, t.d3, true, t);
    expand (m.up3, t.e3, t.d3, 40, 2, t.d2, t);
    expand (m.up2, t.e2, t.d2, 80, 2, t.d1, t);
    expand (m.up1, t.e1, t.d1, 160, 3, t.d0 + kCh, t);         // (une ligne de zéros avant et après)
    addSkip (m.last, t.e0, t.d0 + kCh, kHop);
    for (int f = 0; f < kHop; ++f)
    {
        const float* x = t.d0 + f * kCh;
        Vec u = all (0.0f), v = u, w = u;
        for (int c = 0; c < kCh; c += kVec)
        {
            u = madd (load (m.maskW + c),           load (x + c), u);
            v = madd (load (m.maskW + kCh + c),     load (x + kCh + c), v);
            w = madd (load (m.maskW + 2 * kCh + c), load (x + 2 * kCh + c), w);
        }
        t.mask[f] = sum (add (add (u, v), w)) + m.maskB[0];
    }
    for (int f = 0; f < kHop; f += kVec) store (t.mask + f, sigmoidOf (load (t.mask + f)));
    t.mask[kHop] = t.mask[kHop - 2];

    // Filtre profond
    run (m.dfIn, t.summary, t.b, true, t);
    run (m.df1, t.b, s.df1, 1, t);
    run (m.df2, s.df1, s.df2, 1, t);
    run (m.dfSkip, t.summary, t.b, false, t);
    for (int i = 0; i < 256; i += kVec) store (t.b + i, add (load (t.b + i), load (s.df2 + i)));
    run (m.dfOut, t.b, t.coefs, false, t);
    for (int i = 0; i < kLow * 2 * kTaps; i += kVec) store (t.coefs + i, tanhOf (load (t.coefs + i)));
    run (m.dfSpec, s.c0 + (s.slot + 1) * kCh, row, t.direct, 16, kLow, true);
    for (int f = 0; f < kLow; ++f)
        for (int k = 0; k < 2 * kTaps; ++k) t.coefs[f * 2 * kTaps + k] += t.direct[f * 16 + k];

   #if NOISENET_AVX2
    _mm256_zeroupper();
   #endif
}
