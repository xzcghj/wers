# WERS Szlif

![WERS Szlif](docs/szlif.png)

Mastering w jednej wtyczce serii WERS, VST3 na Windows. Cały łańcuch, który zwykle składa się z kilku wtyczek, jest tu w jednym oknie i w kolejności, w jakiej ustawia go realizator:

**korektor → dynamika w trzech pasmach → stereo → ciepło i clip → limiter true peak → dither**

Do tego pomiar głośności dokładnie taki, jakiego używają serwisy streamingowe i nadawcy (EBU R128 / ITU-R BS.1770). Przycisk **Dopasuj do celu** sam ustawia głośność mastera, aż trafi w wybrany cel, na przykład −14 LUFS.

Dwie zasady, na których to stoi:
- **Nic nie przechodzi przez sufit.** Limiter pilnuje także szczytów między próbkami (true peak), więc master nie przesteruje po konwersji ani po kodowaniu do MP3 czy AAC.
- **Porównujesz brzmienie, nie głośność.** Przycisk **Porównaj** puszcza oryginał dokładnie tak głośno jak master. Głośniej zawsze wydaje się lepsze, a tu to nie ma znaczenia.

## Instalacja

1. Kliknij dwa razy `zainstaluj.bat` w tym folderze. Windows zapyta o zgodę, bo folder `C:\Program Files\Common Files\VST3` wymaga uprawnień administratora.
2. W DAW włącz ponowne skanowanie wtyczek. Szukaj **WERS Szlif** (kategoria Fx / Mastering).

Bez instalatora wystarczy skopiować cały folder `WERS Szlif.vst3` tam, gdzie DAW szuka wtyczek.

## Jak się tym gra

Szlif stawiasz na samym końcu sumy, za wszystkim innym.

1. **Wybierz preset** najbliższy temu, co robisz: gatunek, poprawkę albo głośność.
2. **Puść numer**, najlepiej cały albo najgłośniejszy refren. Po kilku sekundach kliknij **Dopasuj do celu** i graj dalej. Szlif ustawi Głośność, posłucha kilka sekund i poprawi ją jeszcze raz, aż zintegrowana głośność trafi w cel z dokładnością do 0,3 LU. Pod przyciskiem widać, który to krok.
3. **Porównaj.** Przytrzymaj ucho na tym, co się zmieniło: oryginał gra tak samo głośno jak master.
4. **Dither** włącz dopiero na eksport: 16 bitów na CD i pliki 16-bitowe, 24 bity na pliki 24-bitowe.

### Korektor

W dużym oknie widać widmo mastera i krzywą korektora nad nim:
- **cztery kolorowe punkty** to pasma: półka basowa, niski środek, wysoki środek i półka na górę;
- przeciągnij punkt w bok, a zmieni się częstotliwość; w górę i w dół zmienia się poziom;
- **kółko myszy** nad punktem zawęża albo poszerza pasmo;
- **dwuklik** wraca do zera;
- **Shift** podczas przeciągania przesuwa pięć razy dokładniej;
- **mała kropka na dole** to filtr dolny. Przeciągnij ją w prawo, a włączy się i wytnie poddźwięki; dociągnięta do lewej krawędzi wyłącza się.

Pokrętła pod widmem pokazują pasmo, które wybierzesz na liście albo kliknięciem w punkt. Każde pasmo ma tryb:
- **Stereo**: działa na cały dźwięk;
- **Środek**: tylko na środek (wokal, stopa, bas);
- **Boki**: tylko na boki (szerokie gitary, pogłosy, pady). Krzywa boków jest wtedy przerywana, a punkt dostaje literę B.

Za krzywą widać widmo pochylone o 4,5 dB na oktawę, bo tak opada typowa muzyka i po pochyleniu wygląda płasko:
- **szara góra** to balans tonalny, czyli widmo uśrednione z ostatnich kilku sekund;
- **miętowa linia** to widmo teraz;
- **bursztynowy pas** pokazuje, gdzie zwykle leży dobrze zmiksowany master. Jeśli szara góra wychodzi z pasa w basie albo w górze, masz podpowiedź, co poprawić.

### Dynamika

Kompresja w trzech pasmach: niskie, środek i wysokie. Podziały między pasmami to przerywane linie na widmie, a przeciąga się je myszą. Każde pasmo ma:
- **Próg**: od jakiego poziomu zaczyna się ściskać;
- **Zysk**: głośność pasma po kompresji;
- **pasek redukcji**, który pokazuje, ile pasmo właśnie traci;
- **S**, czyli solo: słychać tylko to pasmo.

**Ratio**, **Atak** i **Powrót** są wspólne. Na masterze 1,5–2,5:1 to dużo. Dynamikę włącza przycisk **Włączona**. Pasma zawsze sumują się płasko, więc przy progach na zero nic się nie zmienia.

### Stereo

- **Szerokość**: od mono (0%) przez bez zmian (100%) do podwójnych boków (200%).
- **Mono bas**: wszystko poniżej tej częstotliwości trafia na środek. Bas jest pewny w klubie, na winylu i w telefonie.

Szerokość nie rusza basu poniżej tej granicy, a **suma mono nigdy się nie zmienia**. Miernik korelacji pod spodem robi się koralowy, gdy kanały zaczynają się znosić.

### Barwa

- **Wejście**: poziom przed całym łańcuchem.
- **Ciepło**: łagodne nasycenie jak z taśmy, czyli trochę harmonicznych i zaokrąglone szczyty.
- **Clip**: miękki clip tuż przed limiterem. Zdejmuje najostrzejsze szczyty, więc limiter pracuje mniej i ciszej. Przy 100% clip zaczyna się na samym suficie.

Ciepło i clip liczą się przy czterokrotnie wyższej częstotliwości próbkowania, więc nie dorzucają aliasingu. Pod pokrętłami widać, ile zdejmują ze szczytów.

### Limiter true peak

- **Głośność**: ile wpychasz w limiter. Tym pokrętłem kręci przycisk Dopasuj do celu.
- **Sufit**: najwyższy dozwolony poziom w dBTP. −1 dBTP to bezpieczny wybór pod kodowanie do MP3 i AAC.
- **Powrót** i **Auto**: w trybie Auto samotny szczyt wraca szybko, a gęste limitowanie wolniej, żeby nie zniekształcać.

Obok przewija się historia: szare słupki to poziom wyjścia, a koralowy obszar zwisający z góry to to, co limiter zabiera.

### Głośność

Panel po prawej mierzy master tak, jak zrobi to serwis streamingowy:
- **duża liczba** to głośność zintegrowana z całego odsłuchu, a pod nią czas pomiaru;
- **Do celu**: ile brakuje do wybranego celu;
- **Zakres (LRA)**: jak bardzo zmienia się głośność w czasie;
- **True peak max**: najwyższy szczyt od początku pomiaru;
- **wykres** ostatniej minuty głośności krótkoterminowej z linią celu;
- paski głośności **chwilowej** (400 ms) i **krótkiej** (3 s).

Cel wybierasz z −16, −14, −11 i −9 LUFS. Większość serwisów ścisza wszystko do około −14 LUFS, więc głośniejszy master nie zagra tam głośniej, tylko bardziej płasko. **Zeruj** zaczyna pomiar od nowa. Pomiar zaczyna się od nowa także po zmianie presetu.

### Wyjście

Mierniki szczytów lewego i prawego kanału z zaznaczonym sufitem, aktualny true peak i opóźnienie, które DAW sam wyrównuje. Na dole wybór ditheru:
- **Bez**: do dalszej pracy albo eksportu w 32 bitach;
- **24 bit**;
- **16 bit**;
- **16 bit+**: z kształtowaniem szumu, który ląduje wysoko w paśmie, gdzie mniej go słychać.

**Porównaj**, **Bypass** i przyciski solo nie zapisują się w presetach.

## Presety

23 presety fabryczne w grupach:

| Grupa | Presety |
|---|---|
| **Start** | Neutralnie, Pierwszy szlif |
| **Streaming** | Streaming -14, Streaming głośniej -11, Cicho i dynamicznie -16 |
| **Gatunki** | Pop: błysk i gęstość, Hip-hop: dół z przodu, Klub: na maksa, Rock: ściana gitar, Elektronika: szeroko, Akustycznie: naturalnie, Jazz i klasyka: oddech, Lo-fi: ciepło i kurz |
| **Naprawa** | Za ciemno: otwórz górę, Za jasno: uspokój górę, Mulisty dół: oczyść, Ostre sybilanty i blachy, Dudniący bas: wyrównaj, Za wąsko: poszerz, Bas w mono |
| **Głośność** | Delikatny limiter, Konkurencyjnie, Na maksa |

Preset nie zna poziomu Twojego miksu. Ustawia brzmienie i cel, a w cel trafia przycisk **Dopasuj do celu**.

Własne presety zapisują się w `%APPDATA%\WERS\presets\szlif`. Sloty A/B pozwalają porównać dwa ustawienia.

W folderze `dema` jest każdy preset wyrenderowany na tym samym miksie. Plik `00 bez efektu.wav` to miks przed masteringiem: −20,7 LUFS, szczyty −3 dBFS.

## Jak to działa

- **Korektor** pracuje na środku i bokach: lewy i prawy kanał zamieniają się na M/S, a każde pasmo ma osobny filtr dla środka i dla boków. Filtry liczą się w podwójnej precyzji, bo na masterze nawet szum zaokrągleń przy 20 Hz byłby słyszalny. Ruch pokręteł przesuwa filtry płynnie, w logarytmie częstotliwości, co 16 próbek.
- **Dynamika** dzieli dźwięk zwrotnicami Linkwitz-Riley 4. rzędu. Niskie pasmo dostaje filtr wszechprzepustowy górnego podziału, więc trzy pasma sumują się płasko. Detektor jest stereo, z miękkim kolanem 6 dB.
- **Stereo**: boki przechodzą przez filtr górnoprzepustowy na granicy mono basu, a środek przez filtr wszechprzepustowy o tej samej fazie. Dzięki temu nic się nie rozmywa.
- **Ciepło i clip** liczą się czterokrotnie szybciej: filtry półpasmowe IIR w dwóch stopniach w górę i w dół.
- **Limiter** patrzy 2 ms do przodu. Szczyty mierzy przy czterokrotnym nadpróbkowaniu, filtrem okienkowanego sinc o 128 współczynnikach i liniowej fazie. Potrzebne wzmocnienie to minimum z okna, wygładzone średnią ruchomą o tej samej długości. Matematycznie gwarantuje to, że każdy szczyt zostanie ściszony, zanim dotrze do wyjścia. Na końcu jest jeszcze twarde ograniczenie próbek do sufitu.
- **Głośność** liczy się według ITU-R BS.1770-4: filtr K, bloki 400 ms co 100 ms, bramka bezwzględna −70 LUFS i względna −10 LU. Zakres (LRA) liczy się według EBU Tech 3342. Bramki działają na histogramach co 0,1 dB, więc pomiar całego albumu nic nie alokuje.
- **Dopasuj do celu** zmienia Głośność o tyle, ile brakuje do celu. Każdy następny krok bierze poprawkę na to, ile limiter zabrał, metodą siecznych z dwóch ostatnich pomiarów.
- **Porównaj** puszcza wejście opóźnione dokładnie tak jak master, pomnożone przez różnicę głośności krótkoterminowej wejścia i wyjścia.

## Budowanie

Szlif to samodzielny projekt CMake w tym folderze. Wspólny wygląd serii bierze z `../../libs/ui`.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\szl_dsp_tests.exe
build\Release\szl_plugin_tests.exe
```

Szybciej, z lokalnymi kopiami JUCE i doctest: `-DFETCHCONTENT_SOURCE_DIR_JUCE=<folder>` i `-DFETCHCONTENT_SOURCE_DIR_DOCTEST=<folder>`. Gotowa wtyczka jest w `build\WersSzlif_artefacts\Release\VST3\WERS Szlif.vst3`.

Dodatkowe programy:
- `szl_ui_shots <folder>` robi zrzuty okna przy grającej muzyce;
- `szl_render <folder> [plik.wav]` przepuszcza plik (albo wbudowany miks) przez wszystkie presety. Wypisuje głośność, zakres, true peak i największą redukcję limitera.

### Co sprawdzają testy

- Łańcuch bez ustawień jest płaski od 30 Hz do 18 kHz z dokładnością do 0,1 dB. Opóźnienie jest dokładnie takie, jakie wtyczka zgłasza DAW-owi.
- Każde pasmo korektora robi to, co rysuje krzywa (różnica poniżej 0,15 dB od 20 Hz do 16 kHz). Pasmo na środku nie rusza boków, a pasmo na bokach nie rusza środka.
- Trzy pasma dynamiki sumują się płasko (0,1 dB). Pasmo ściska tylko swoje częstotliwości, dokładnie według progu i ratio. Zysk pasma podnosi tylko je, a solo przepuszcza tylko swoje pasmo.
- Szerokość 200% podnosi boki o 6 dB, a 0% daje czyste mono. Mono bas zabiera boki poniżej granicy, a suma mono nie zmienia się nigdy.
- Limiter z Głośnością +18 dB trzyma true peak pod sufitem (−0,1, −1 i −3 dBTP). Sprawdza to niezależny pomiar przy 16-krotnym nadpróbkowaniu: najwyżej 0,05 dB ponad sufit, a w próbkach nigdy ponad. Łapie też szczyt, który leży między próbkami, a poniżej sufitu nic nie zmienia.
- Głośność: ton odniesienia daje −23,0 LUFS przy 44,1–192 kHz. Przypadek 3 z EBU Tech 3341 (−36/−23/−36) daje −23,0 LUFS, a przypadek 1 z EBU Tech 3342 daje zakres 10 LU. Cisza jest odcinana bramką, a true peak między próbkami jest mierzony z dokładnością do 0,3 dB.
- Porównanie gra oryginał tak głośno jak master (0,05 dB), próbka w próbkę jako opóźnione wejście.
- Ciepło dodaje harmoniczne i prawie nie zmienia cichych dźwięków. Clip zdejmuje to, co wystaje, a dither 16 bit daje dokładnie 16-bitowe wartości i szum około −96 dBFS.
- Kręcenie wszystkimi pokrętłami w trakcie grania nie klika. Skrajne ustawienia przy 22–192 kHz nie dają NaN, a wątek audio nic nie alokuje, także przy zmianie presetów.
- Każdy z 23 presetów gra czysto i nie przekracza swojego sufitu, ani w próbkach, ani w true peak. Stan projektu wraca w całości, a uszkodzony stan jest ignorowany. Bypass płynnie wraca do suchego sygnału z tym samym opóźnieniem, a mono działa.
- Dopasuj do celu trafia z −27 LUFS w −11 LUFS z dokładnością do 0,4 LU w najwyżej czterech krokach.
- Myszą na widmie: przeciąganie punktu zmienia częstotliwość i poziom, Shift daje piątą część ruchu, kółko zmienia dobroć, a dwuklik resetuje. Filtr dolny wyłącza się przy lewej krawędzi, a podziały dynamiki nie przechodzą przez siebie. Cele, wybór pasma, porównanie i skalowanie okna też działają.
- pluginval na rygorze 10 przechodzi, a walidator VST3 Steinberga przechodzi 47 z 47 testów.
