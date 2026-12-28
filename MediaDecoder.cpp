#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <mfapi.h>
 #include <mferror.h>
 #include <mfidl.h>
 #include <mfreadwrite.h>
#endif

#include "MediaDecoder.h"
#include <cstdint>
#include <cstring>

#if defined (_WIN32)
namespace
{
/** Pointeur COM minimal. */
template <typename T>
struct Com
{
    Com() = default;
    ~Com() { reset(); }
    void reset() { if (p != nullptr) p->Release(); p = nullptr; }
    T* operator->() const { return p; }
    T** out() { reset(); return &p; }
    T* p = nullptr;
    JUCE_DECLARE_NON_COPYABLE (Com)
};

/** Media Foundation est chargé à la demande : si Windows ne l'a pas (éditions « N »), l'appli démarre quand même. */
struct MediaFoundation
{
    using StartupFn    = HRESULT (WINAPI*) (ULONG, DWORD);
    using ShutdownFn   = HRESULT (WINAPI*)();
    using MediaTypeFn  = HRESULT (WINAPI*) (IMFMediaType**);
    using ReaderFn     = HRESULT (WINAPI*) (LPCWSTR, IMFAttributes*, IMFSourceReader**);

    StartupFn startup = nullptr;
    ShutdownFn shutdown = nullptr;
    MediaTypeFn createMediaType = nullptr;
    ReaderFn createReader = nullptr;

    static const MediaFoundation& get()
    {
        static const MediaFoundation mf;
        return mf;
    }
    bool available() const { return startup != nullptr && shutdown != nullptr && createMediaType != nullptr && createReader != nullptr; }

private:
    template <typename Fn>
    static Fn load (HMODULE m, const char* name) { return m != nullptr ? reinterpret_cast<Fn> (reinterpret_cast<void*> (GetProcAddress (m, name))) : nullptr; }

    MediaFoundation()
    {
        const auto plat = LoadLibraryExW (L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto rw   = LoadLibraryExW (L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        startup         = load<StartupFn> (plat, "MFStartup");
        shutdown        = load<ShutdownFn> (plat, "MFShutdown");
        createMediaType = load<MediaTypeFn> (plat, "MFCreateMediaType");
        createReader    = load<ReaderFn> (rw, "MFCreateSourceReaderFromURL");
    }
};

constexpr DWORD kAudio = (DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM;

/** Demande au décodeur du son non compressé, en flottant ou en 16 bits. */
bool setOutput (const MediaFoundation& mf, IMFSourceReader* reader, const GUID& subtype)
{
    Com<IMFMediaType> type;
    return SUCCEEDED (mf.createMediaType (type.out()))
        && SUCCEEDED (type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio))
        && SUCCEEDED (type->SetGUID (MF_MT_SUBTYPE, subtype))
        && SUCCEEDED (reader->SetCurrentMediaType (kAudio, nullptr, type.p));
}

/** Format du son que rend le décodeur. */
struct Format
{
    UINT32 channels = 0, rate = 0, bytes = 0;      // bytes : par valeur
    bool isFloat = false;

    bool read (IMFSourceReader* reader)
    {
        Com<IMFMediaType> type;
        GUID subtype {};
        UINT32 bits = 0;
        if (FAILED (reader->GetCurrentMediaType (kAudio, type.out()))
            || FAILED (type->GetGUID (MF_MT_SUBTYPE, &subtype))
            || FAILED (type->GetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, &channels))
            || FAILED (type->GetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate)))
            return false;
        isFloat = IsEqualGUID (subtype, MFAudioFormat_Float) != 0;
        if (FAILED (type->GetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) || bits == 0) bits = isFloat ? 32 : 16;
        bytes = bits / 8;
        return channels >= 1 && channels <= 8 && rate >= 8000 && rate <= 384000 && (isFloat ? bytes == 4 : bytes >= 2 && bytes <= 4);
    }

    float value (const BYTE* p) const noexcept
    {
        if (isFloat) { float f; std::memcpy (&f, p, 4); return f; }
        std::int32_t v = 0;                        // entier 16, 24 ou 32 bits, calé en haut d'un 32 bits
        std::memcpy (reinterpret_cast<BYTE*> (&v) + 4 - bytes, p, bytes);
        return (float) ((double) v / 2147483648.0);
    }
};
} // namespace

juce::String mediadecoder::extraWildcard()
{
    return MediaFoundation::get().available() ? ";*.m4a;*.aac;*.wma;*.mp4;*.m4v;*.mov;*.webm;*.opus" : "";
}

bool mediadecoder::decode (const juce::File& file, juce::AudioBuffer<float>& audio, double& sampleRate, double maxSeconds,
                           const std::function<bool()>& shouldStop, juce::String& error)
{
    const auto& mf = MediaFoundation::get();
    if (! mf.available()) return false;

    const bool comOk = SUCCEEDED (CoInitializeEx (nullptr, COINIT_MULTITHREADED));
    const bool mfOk = SUCCEEDED (mf.startup (MF_VERSION, MFSTARTUP_LITE));
    bool ok = false;

    if (mfOk)
    {
        Com<IMFSourceReader> reader;
        if (SUCCEEDED (mf.createReader (file.getFullPathName().toWideCharPointer(), nullptr, reader.out()))
            && SUCCEEDED (reader->SetStreamSelection ((DWORD) MF_SOURCE_READER_ALL_STREAMS, FALSE))
            && SUCCEEDED (reader->SetStreamSelection (kAudio, TRUE)))
        {
            Format f;                              // (« file » est le fichier, « f » le format du son)
            if ((setOutput (mf, reader.p, MFAudioFormat_Float) || setOutput (mf, reader.p, MFAudioFormat_PCM)) && f.read (reader.p))
            {
                std::vector<float> left, right;
                ok = true;

                for (;;)
                {
                    if (shouldStop != nullptr && shouldStop()) { ok = false; break; }
                    DWORD flags = 0;
                    Com<IMFSample> sample;
                    if (FAILED (reader->ReadSample (kAudio, 0, nullptr, &flags, nullptr, sample.out()))) { ok = ! left.empty(); break; }
                    // Le décodeur découvre parfois le vrai format en lisant le début (AAC « HE » : 22 -> 44 kHz)
                    if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0)
                    {
                        const auto before = f;
                        if (! f.read (reader.p)) { ok = false; break; }
                        if (f.rate != before.rate || f.channels != before.channels)
                        {
                            if (left.size() > before.rate) { f = before; break; }      // en plein milieu : on garde ce qu'on a
                            left.clear();
                            right.clear();
                        }
                    }
                    if (sample.p != nullptr)
                    {
                        Com<IMFMediaBuffer> buffer;
                        BYTE* bytes = nullptr;
                        DWORD size = 0;
                        if (SUCCEEDED (sample->ConvertToContiguousBuffer (buffer.out())) && SUCCEEDED (buffer->Lock (&bytes, nullptr, &size)))
                        {
                            const size_t frames = size / (f.channels * f.bytes);
                            for (size_t i = 0; i < frames; ++i)
                            {
                                float v[8] = {};
                                for (UINT32 c = 0; c < f.channels; ++c)
                                    v[c] = f.value (bytes + (i * f.channels + c) * f.bytes);
                                // Son « cinéma » (5.1…) ramené en stéréo : voix du centre et ambiance comprises
                                float l = v[0], r = f.channels > 1 ? v[1] : v[0];
                                if (f.channels >= 3) { l += 0.707f * v[2]; r += 0.707f * v[2]; }
                                if (f.channels >= 6) { l += 0.5f * v[4]; r += 0.5f * v[5]; }
                                left.push_back (l);
                                if (f.channels > 1) right.push_back (r);
                            }
                            buffer->Unlock();
                        }
                    }
                    if ((double) left.size() > maxSeconds * f.rate)
                    {
                        error = juce::String::fromUTF8 ("Trop long (") + juce::String (juce::roundToInt (maxSeconds / 60.0)) + " min max) : " + file.getFileName();
                        ok = false;
                        break;
                    }
                    if ((flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR)) != 0) break;
                }

                if (ok && ! left.empty())
                {
                    audio.setSize (f.channels > 1 ? 2 : 1, (int) left.size());
                    audio.copyFrom (0, 0, left.data(), (int) left.size());
                    if (f.channels > 1) audio.copyFrom (1, 0, right.data(), (int) right.size());
                    sampleRate = (double) f.rate;
                }
                else
                    ok = false;
            }
        }
        mf.shutdown();
    }
    if (comOk) CoUninitialize();
    return ok;
}

#else

juce::String mediadecoder::extraWildcard() { return {}; }

bool mediadecoder::decode (const juce::File&, juce::AudioBuffer<float>&, double&, double, const std::function<bool()>&, juce::String&)
{
    return false;
}
#endif
