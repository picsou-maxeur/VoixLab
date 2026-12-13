# Correctif VoixLab pour JUCE 7.0.12 (WASAPI, périphérique d'ENTRÉE SEULE).
#
# Problème d'origine : la boucle « entrée seule » de JUCE fait UN seul appel audio par
# événement Windows. Si le fil audio prend du retard (pic de charge), les paquets en attente
# s'accumulent dans la réserve et n'en ressortent jamais : la latence du micro grimpe à chaque
# accroc, jusqu'à saturer la réserve et perdre des paquets (coupures).
# Correctif : tant que la réserve contient un bloc complet, on le traite tout de suite au lieu
# d'attendre le prochain événement.
#
# Usage : cmake -DJUCE_DIR=<dossier source de JUCE> -P PatchJuceWasapi.cmake
# (appelé automatiquement par CMakeLists.txt au téléchargement de JUCE ; sans effet s'il est déjà appliqué)

set(f "${JUCE_DIR}/modules/juce_audio_devices/native/juce_WASAPI_windows.cpp")
if(NOT EXISTS "${f}")
    message(FATAL_ERROR "VoixLab : fichier JUCE introuvable : ${f}")
endif()

file(READ "${f}" src)
string(FIND "${src}" "VoixLab patch" already)
if(NOT already EQUAL -1)
    return()
endif()
string(REPLACE "\r\n" "\n" src "${src}")

set(old [=[
                if (outputDevice == nullptr)
                {
                    if (WaitForSingleObject (inputDevice->clientEvent, 1000) == WAIT_TIMEOUT)
                        break;

                    inputDevice->handleDeviceBuffer();

                    if (inputDevice->getNumSamplesInReservoir() < bufferSize)
                        continue;
                }
]=])

set(new [=[
                if (outputDevice == nullptr)
                {
                    // VoixLab patch: drain the reservoir (one callback per full block) before waiting
                    // for the next event, otherwise every thread hiccup adds latency forever.
                    if (inputDevice->getNumSamplesInReservoir() < bufferSize)
                    {
                        if (WaitForSingleObject (inputDevice->clientEvent, 1000) == WAIT_TIMEOUT)
                            break;

                        inputDevice->handleDeviceBuffer();

                        if (inputDevice->getNumSamplesInReservoir() < bufferSize)
                            continue;
                    }
                }
]=])

string(FIND "${src}" "${old}" pos)
if(pos EQUAL -1)
    message(FATAL_ERROR "VoixLab : version de JUCE inattendue, impossible d'appliquer le correctif WASAPI.")
endif()
string(REPLACE "${old}" "${new}" src "${src}")
file(WRITE "${f}" "${src}")
message(STATUS "VoixLab : correctif WASAPI (entrée seule) appliqué à JUCE.")
