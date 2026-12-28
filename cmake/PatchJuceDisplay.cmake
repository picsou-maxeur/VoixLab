# Correctif VoixLab pour JUCE 7.0.12 (affichage sous Windows).
#
# Problème d'origine : JUCE ne redessine une fenêtre que quand la carte graphique annonce un
# rafraîchissement d'écran (IDXGIOutput::WaitForVBlank). Si cette annonce ne vient pas (machine
# virtuelle, bureau à distance, écran virtuel, pilote graphique de base), l'interface reste figée
# alors que l'appli tourne. À l'inverse, certains pilotes répondent tout de suite quand l'écran est
# éteint : un cœur du processeur tourne alors à fond pour rien.
# Correctif : à défaut d'annonce, on redessine 60 fois par seconde avec une simple attente.
#
# Usage : cmake -DJUCE_DIR=<dossier source de JUCE> -P PatchJuceDisplay.cmake
# (appelé automatiquement par CMakeLists.txt au téléchargement de JUCE ; sans effet s'il est déjà appliqué)

set(f "${JUCE_DIR}/modules/juce_gui_basics/native/juce_Windowing_windows.cpp")
if(NOT EXISTS "${f}")
    message(FATAL_ERROR "VoixLab : fichier JUCE introuvable : ${f}")
endif()

file(READ "${f}" src)
string(FIND "${src}" "VoixLab patch" already)
if(NOT already EQUAL -1)
    return()
endif()
string(REPLACE "\r\n" "\n" src "${src}")

macro(voixlab_replace old new)
    string(FIND "${src}" "${old}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "VoixLab : version de JUCE inattendue, impossible d'appliquer le correctif d'affichage.")
    endif()
    string(REPLACE "${old}" "${new}" src "${src}")
endmacro()

# 1. L'attente du rafraîchissement : solution de secours si l'écran n'annonce rien.
set(old1 [=[            if (output->WaitForVBlank() == S_OK)
                triggerAsyncUpdate();
            else
                Thread::sleep (1);
]=])
set(new1 [=[            // VoixLab patch: keep painting (~60 fps) when the display gives no usable vertical blank.
            const auto start = Time::getMillisecondCounterHiRes();
            const bool ok = output != nullptr && output->WaitForVBlank() == S_OK;
            tooFast = (ok && Time::getMillisecondCounterHiRes() - start < 0.5) ? tooFast + 1 : 0;

            if (! ok || tooFast > 4)
                Thread::sleep (16);

            triggerAsyncUpdate();
]=])
voixlab_replace("${old1}" "${new1}")

set(old2 [=[    ComSmartPtr<IDXGIOutput> output;
    HMONITOR monitor = nullptr;
]=])
set(new2 [=[    ComSmartPtr<IDXGIOutput> output;
    int tooFast = 0;
    HMONITOR monitor = nullptr;
]=])
voixlab_replace("${old2}" "${new2}")

# 2. Écran inconnu de DXGI : un fil sans sortie, qui utilise l'attente simple.
set(old3 [=[        monitor = getMonitorFromOutput (output);
    }
]=])
set(new3 [=[        if (output != nullptr)
            monitor = getMonitorFromOutput (output);
    }
]=])
voixlab_replace("${old3}" "${new3}")

set(old4 [=[                    threads.emplace_back (std::make_unique<VSyncThread> (output, monitor, listener));
                    return;
                }

                ++i;
            }
        }
    }
]=])
set(new4 [=[                    threads.emplace_back (std::make_unique<VSyncThread> (output, monitor, listener));
                    return;
                }

                ++i;
            }
        }

        threads.emplace_back (std::make_unique<VSyncThread> (ComSmartPtr<IDXGIOutput>(), monitor, listener));
    }
]=])
voixlab_replace("${old4}" "${new4}")

set(old5 [=[        UINT i = 0;
        ComSmartPtr<IDXGIAdapter> adapter;

        while (factory->EnumAdapters]=])
set(new5 [=[        UINT i = 0;
        ComSmartPtr<IDXGIAdapter> adapter;

        while (factory != nullptr && factory->EnumAdapters]=])
voixlab_replace("${old5}" "${new5}")

file(WRITE "${f}" "${src}")
message(STATUS "VoixLab : correctif d'affichage (rafraîchissement de secours) appliqué à JUCE.")
