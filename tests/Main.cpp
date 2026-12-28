// Tests automatiques de VoixLab : aucun micro, aucun son réel, aucun réglage de l'utilisateur touché.
// Code de retour : nombre de vérifications en échec.
#include "TestKit.h"

void callTests (testkit::Report&);
void engineTests (testkit::Report&);
void soundTests (testkit::Report&);
void packTests (testkit::Report&);
void profileTests (testkit::Report&);
void trialTests (testkit::Report&);
void backupTests (testkit::Report&);
void updateTests (testkit::Report&);

int main (int argc, char** argv)
{
    // Réglages et sons dans un dossier temporaire
    const auto home = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("voixlab-tests", {});
    home.createDirectory();
    Settings::folderForTests() = home;

    testkit::Report report;
    {
        const juce::ScopedJuceInitialiser_GUI init;
        const juce::StringArray only (argv + 1, argc - 1);
        auto want = [&] (const char* name) { return only.isEmpty() || only.contains (name); };
        if (want ("appel")) callTests (report);
        if (want ("moteur")) engineTests (report);
        if (want ("sons")) soundTests (report);
        if (want ("packs")) packTests (report);
        if (want ("profils")) profileTests (report);
        if (want ("essai")) trialTests (report);
        if (want ("sauvegardes")) backupTests (report);
        if (want ("maj")) updateTests (report);
    }
    home.deleteRecursively();
    std::printf ("\n%d vérifications réussies, %d en échec\n", report.passed, report.failed);
    return report.failed;
}
