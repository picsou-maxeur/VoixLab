#pragma once

#include <atomic>
#include <cstdint>

/**
    Ce que VoixLab a le droit d'envoyer dans l'appel. Un seul état, partagé par le moteur audio, le
    bandeau, les raccourcis, le menu près de l'horloge, le mode compact et la mini-fenêtre.

    Quatre raisons indépendantes de couper la voix ; elle ne repart que quand aucune n'est active :
      - muted     « Couper mon micro »       choix manuel, gardé après un redémarrage
      - silence   « Silence général »        coupe aussi les sons, gardé après un redémarrage
      - held      « Couper en maintenant »   tant que la touche est enfoncée
      - trial     essai privé                (comparaison de voix)

    Chaque nouvelle coupure change `epoch`. Le moteur compare ce numéro au dernier qu'il a traité :
    même une coupure plus courte qu'un bloc audio vide toutes ses mémoires (retards, échos, ponts…).
    Rien de ce qui a été dit pendant une coupure ne peut donc ressortir à la reprise.
*/
class CallGate
{
public:
    enum Reason : std::uint32_t { muted = 1, silence = 2, held = 4, trial = 8 };

    struct View
    {
        std::uint32_t flags = 0, epoch = 0;
        bool voiceOpen() const noexcept  { return flags == 0; }
        bool soundsOpen() const noexcept { return (flags & silence) == 0; }
        bool silent() const noexcept     { return (flags & silence) != 0; }
        bool has (Reason r) const noexcept { return (flags & r) != 0; }
    };

    /** Renvoie true si l'état a changé. */
    bool set (Reason r, bool on) noexcept
    {
        auto now = state.load();
        for (;;)
        {
            const auto flags = (std::uint32_t) now, epoch = (std::uint32_t) (now >> 32);
            if (((flags & r) != 0) == on) return false;
            const auto next = on ? pack (flags | r, epoch + 1) : pack (flags & ~(std::uint32_t) r, epoch);
            if (state.compare_exchange_weak (now, next)) return true;
        }
    }

    /** État complet, lu d'un seul coup (tous les fils). */
    View read() const noexcept
    {
        const auto s = state.load (std::memory_order_acquire);
        return { (std::uint32_t) s, (std::uint32_t) (s >> 32) };
    }
    bool has (Reason r) const noexcept { return read().has (r); }

private:
    static std::uint64_t pack (std::uint32_t flags, std::uint32_t epoch) noexcept { return ((std::uint64_t) epoch << 32) | flags; }
    std::atomic<std::uint64_t> state { 0 };
};
