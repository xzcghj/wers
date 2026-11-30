#include "FactoryPresets.h"
#include "Params.h"

namespace szl {

// Values are in the units the controls show: dB, Hz, ms, % and the ratio as a number. EQ modes: 0 stereo,
// 1 middle, 2 sides; switches are 0 or 1. Anything left out takes its default: a flat EQ, dynamics off,
// width 100%, no warmth or clip, the limiter at -1 dBTP with no drive, a target of -14 LUFS.
std::vector<wers::ui::FactoryPreset> factoryPresets() {
    using namespace ids;
    constexpr const char* start = "Start";
    constexpr const char* streaming = "Streaming";
    constexpr const char* gatunki = "Gatunki";
    constexpr const char* naprawa = "Naprawa";
    constexpr const char* glosnosc = "Głośność";
    return {
        { "Neutralnie", {}, start, "Tylko limiter na -1 dBTP. Nic nie barwi, pilnuje szczytów." },
        { "Pierwszy szlif", { { eqDb[0], 1.0f }, { eqHz[0], 80.0f }, { eqDb[3], 1.5f }, { eqHz[3], 12000.0f }, { dynOn, 1.0f }, { ratio, 1.5f }, { threshold[0], -24.0f }, { threshold[1], -24.0f }, { threshold[2], -26.0f }, { warmth, 15.0f }, { drive, 4.0f } },
          start, "Odrobina dołu i powietrza, lekkie sklejenie i trochę głośności. Dobry początek do wszystkiego." },

        { "Streaming -14", { { dynOn, 1.0f }, { ratio, 1.8f }, { threshold[0], -22.0f }, { threshold[1], -22.0f }, { threshold[2], -24.0f }, { clip, 15.0f }, { drive, 6.0f }, { ceiling, -1.0f }, { target, -14.0f } },
          streaming, "Pod normalizację serwisów: -14 LUFS, -1 dBTP. Nic nie zostanie ściszone, nic nie przesteruje po kodowaniu." },
        { "Streaming głośniej -11", { { dynOn, 1.0f }, { ratio, 2.0f }, { threshold[0], -22.0f }, { threshold[1], -21.0f }, { threshold[2], -23.0f }, { warmth, 20.0f }, { clip, 35.0f }, { drive, 9.0f }, { ceiling, -1.0f }, { target, -11.0f } },
          streaming, "Głośniej niż norma, ale wciąż z oddechem. Serwis ściszy o kilka dB, za to master brzmi gęsto." },
        { "Cicho i dynamicznie -16", { { dynOn, 1.0f }, { ratio, 1.4f }, { threshold[0], -26.0f }, { threshold[1], -26.0f }, { threshold[2], -28.0f }, { drive, 3.0f }, { ceiling, -1.5f }, { limRelease, 300.0f }, { target, -16.0f } },
          streaming, "Dla muzyki, która ma oddychać: zostawia dynamikę i trafia w ciche normy." },

        { "Pop: błysk i gęstość", { { eqDb[0], 1.0f }, { eqHz[0], 70.0f }, { eqDb[2], 1.0f }, { eqHz[2], 3000.0f }, { eqQ[2], 0.8f }, { eqDb[3], 2.0f }, { eqHz[3], 12000.0f }, { dynOn, 1.0f }, { ratio, 2.0f }, { threshold[0], -22.0f }, { threshold[1], -20.0f }, { threshold[2], -22.0f }, { width, 115.0f }, { bassMono, 120.0f }, { warmth, 20.0f }, { clip, 30.0f }, { drive, 9.0f }, { target, -11.0f } },
          gatunki, "Jasna góra, równy środek, szerokie stereo i bas w mono. Radiowo." },
        { "Hip-hop: dół z przodu", { { eqDb[0], 2.0f }, { eqHz[0], 60.0f }, { eqDb[1], -1.5f }, { eqHz[1], 300.0f }, { eqQ[1], 1.0f }, { eqDb[3], 1.5f }, { eqHz[3], 10000.0f }, { dynOn, 1.0f }, { xLow, 120.0f }, { ratio, 2.0f }, { threshold[0], -18.0f }, { bandGain[0], 1.0f }, { threshold[1], -22.0f }, { threshold[2], -24.0f }, { bassMono, 140.0f }, { clip, 40.0f }, { drive, 10.0f }, { target, -10.0f } },
          gatunki, "Stopa i 808 mocne i równe, wokal czysty nad nimi. Bas zawsze na środku." },
        { "Klub: na maksa", { { eqDb[0], 1.5f }, { eqHz[0], 50.0f }, { eqDb[1], -2.0f }, { eqHz[1], 250.0f }, { eqDb[3], 2.0f }, { eqHz[3], 14000.0f }, { dynOn, 1.0f }, { ratio, 2.5f }, { threshold[0], -20.0f }, { threshold[1], -20.0f }, { threshold[2], -22.0f }, { width, 120.0f }, { bassMono, 160.0f }, { warmth, 25.0f }, { clip, 60.0f }, { drive, 13.0f }, { ceiling, -0.5f }, { target, -8.0f } },
          gatunki, "Głośno, szeroko u góry, bas w mono. Na nagłośnienie i do grania z innymi numerami w secie." },
        { "Rock: ściana gitar", { { eqDb[1], -1.0f }, { eqHz[1], 400.0f }, { eqDb[2], 1.5f }, { eqHz[2], 2500.0f }, { eqDb[3], 1.0f }, { eqHz[3], 9000.0f }, { dynOn, 1.0f }, { ratio, 2.0f }, { threshold[0], -20.0f }, { threshold[1], -18.0f }, { threshold[2], -22.0f }, { warmth, 35.0f }, { clip, 30.0f }, { drive, 9.0f }, { target, -10.0f } },
          gatunki, "Mniej tektury w niskim środku, więcej zadziora. Ciepło dokleja gitary do bębnów." },
        { "Elektronika: szeroko", { { eqDb[3], 2.0f }, { eqHz[3], 12000.0f }, { dynOn, 1.0f }, { ratio, 2.0f }, { threshold[0], -20.0f }, { threshold[1], -22.0f }, { threshold[2], -22.0f }, { width, 140.0f }, { bassMono, 200.0f }, { clip, 40.0f }, { drive, 10.0f }, { target, -10.0f } },
          gatunki, "Pady i syntezatory szeroko, wszystko poniżej 200 Hz w mono. Twarde i czyste." },
        { "Akustycznie: naturalnie", { { eqDb[3], 1.0f }, { eqHz[3], 14000.0f }, { warmth, 10.0f }, { drive, 3.0f }, { limRelease, 250.0f }, { target, -16.0f } },
          gatunki, "Gitara, głos, fortepian: tylko trochę powietrza i ostrożny limiter." },
        { "Jazz i klasyka: oddech", { { drive, 2.0f }, { limRelease, 400.0f }, { ceiling, -1.0f }, { target, -18.0f } },
          gatunki, "Prawie nic: limiter łapie tylko najgłośniejsze szczyty, dynamika zostaje cała." },
        { "Lo-fi: ciepło i kurz", { { lowCut, 40.0f }, { eqDb[1], 1.5f }, { eqHz[1], 250.0f }, { eqDb[3], -4.0f }, { eqHz[3], 8000.0f }, { width, 80.0f }, { warmth, 70.0f }, { drive, 6.0f }, { target, -13.0f } },
          gatunki, "Ciemna góra, gruby niski środek, węższe stereo i dużo ciepła. Jak z kasety." },

        { "Za ciemno: otwórz górę", { { eqDb[2], 1.5f }, { eqHz[2], 4000.0f }, { eqQ[2], 0.7f }, { eqDb[3], 3.0f }, { eqHz[3], 10000.0f } },
          naprawa, "Miks brzmi jak przez koc: więcej czytelności i powietrza, bez ostrości." },
        { "Za jasno: uspokój górę", { { eqDb[2], -1.5f }, { eqHz[2], 3500.0f }, { eqQ[2], 1.2f }, { eqDb[3], -2.5f }, { eqHz[3], 9000.0f } },
          naprawa, "Męczące, szkliste blachy i wokal: łagodniej w 3-4 kHz i u samej góry." },
        { "Mulisty dół: oczyść", { { lowCut, 30.0f }, { eqDb[0], -1.0f }, { eqHz[0], 120.0f }, { eqDb[1], -3.0f }, { eqHz[1], 250.0f }, { eqQ[1], 1.2f } },
          naprawa, "Za dużo 200-300 Hz i podgłośnego dudnienia: bas robi się zwarty i wyraźny." },
        { "Ostre sybilanty i blachy", { { dynOn, 1.0f }, { xHigh, 5000.0f }, { ratio, 3.0f }, { threshold[0], 0.0f }, { threshold[1], 0.0f }, { threshold[2], -30.0f }, { attack, 3.0f }, { release, 80.0f } },
          naprawa, "Tylko wysokie pasmo ściska się na „s” i talerzach. Reszta zostaje nietknięta." },
        { "Dudniący bas: wyrównaj", { { dynOn, 1.0f }, { xLow, 120.0f }, { ratio, 3.0f }, { threshold[0], -26.0f }, { threshold[1], 0.0f }, { threshold[2], 0.0f }, { attack, 30.0f }, { release, 150.0f } },
          naprawa, "Nuty basu wychodzą nierówno: niskie pasmo trzyma je na jednym poziomie." },
        { "Za wąsko: poszerz", { { width, 140.0f }, { bassMono, 150.0f }, { eqDb[3], 1.5f }, { eqHz[3], 10000.0f }, { eqMode[3], 2.0f } },
          naprawa, "Szersze stereo i błysk tylko w bokach. Suma mono się nie zmienia." },
        { "Bas w mono", { { bassMono, 150.0f } },
          naprawa, "Wszystko poniżej 150 Hz na środek: pewny dół w klubie, na winylu i w telefonie." },

        { "Delikatny limiter", { { drive, 3.0f }, { limRelease, 300.0f } },
          glosnosc, "Trzy decybele więcej, bez słyszalnej pracy." },
        { "Konkurencyjnie", { { dynOn, 1.0f }, { ratio, 1.6f }, { threshold[0], -22.0f }, { threshold[1], -22.0f }, { threshold[2], -22.0f }, { warmth, 15.0f }, { clip, 40.0f }, { drive, 10.0f }, { target, -10.0f } },
          glosnosc, "Głośno jak współczesne wydania. Clip zdejmuje szczyty, limiter pracuje mniej." },
        { "Na maksa", { { dynOn, 1.0f }, { ratio, 2.5f }, { threshold[0], -24.0f }, { threshold[1], -24.0f }, { threshold[2], -24.0f }, { warmth, 25.0f }, { clip, 70.0f }, { drive, 16.0f }, { ceiling, -0.3f }, { target, -7.0f } },
          glosnosc, "Ściana dźwięku. Uważaj: przy takiej głośności słychać już zniekształcenia." },
    };
}

juce::StringArray presetExcludedIds() { return { ids::bypass, ids::compare, ids::solo[0], ids::solo[1], ids::solo[2] }; }

} // namespace szl
