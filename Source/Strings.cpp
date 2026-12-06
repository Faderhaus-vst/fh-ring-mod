// FH Ring Mod: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.frequency",  "Frequency",  "Frequenz" },
        { "param.bias",       "Bias",       "Bias" },
        { "param.spread",     "Spread",     "Spread" },
        { "param.mix",        "Mix",        "Mix" },
        { "param.rectify",    "Rectify",    "Rectify" },

        // Anzeige
        { "label.carrier",    "Carrier {0}",          "Träger {0}" },
        { "label.probe",      "1 kHz tone → output",  "1-kHz-Ton → Ausgang" },

        // Werks-Presets (Kategorien Bewegung, Kreativ stehen im Kit)
        { "Stereo-Zittern",       "Stereo Shiver",       "Stereo-Zittern" },
        { "Leichtes Klingeln",    "Light Ringing",       "Leichtes Klingeln" },
        { "Glocke",               "Bell",                "Glocke" },
        { "Biss in den Mitten",   "Midrange Bite",       "Biss in den Mitten" },
        { "Metall",               "Metal",               "Metall" },
        { "Roboter",              "Robot",               "Roboter" },
        { "Zerbröseln",           "Crumble",             "Zerbröseln" },
        { "Funkstörung",          "Radio Interference",  "Funkstörung" },
    };
    return table;
}
