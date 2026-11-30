# WERS

Seria darmowych wtyczek VST3 na Windows do wokalu i miksu. *Free VST3 plugins for Windows (UI in Polish).*

| Wtyczka | Co robi |
| --- | --- |
| **WERS** | Sprawdza, czy każde słowo w numerze jest słyszalne na telefonie, w słuchawkach, w aucie, i naprawia te, które giną pod bitem |
| **WERS Barwa** | Saturator pod wokal: dodaje barwę samogłoskom, a głoski syczące zostawia czyste |
| **WERS Refren** | Z jednego głosu robi dubel, chór, ekipę, harmonie i efekty. 124 gotowe presety |
| **WERS Docisk** | Czysty, precyzyjny kompresor z historią poziomu i krzywą, którą przeciągasz myszą. 27 presetów |
| **WERS Lampa** | Kompresor z charakterem: optyczny albo lampowy, ze wskaźnikiem VU. Równo, gęsto i ciepło. 26 presetów |
| **WERS Powiew** | Dynamiczna obecność i powietrze na górze pasma, bez syczenia. 22 presety |
| **WERS Pogłos** | Algorytmiczny pogłos: osiem algorytmów, trzy epoki brzmienia, 60 presetów |
| **WERS Szlif** | Mastering w jednej wtyczce: korektor, dynamika w trzech pasmach, stereo, limiter true peak i pomiar LUFS, który sam trafia w cel. 23 presety |

![WERS](docs/img/wers.png)

<p>
  <img src="docs/img/barwa.png" width="49%" alt="WERS Barwa">
  <img src="docs/img/refren.png" width="49%" alt="WERS Refren">
</p>

<p>
  <img src="plugins/docisk/docs/docisk.png" width="49%" alt="WERS Docisk">
  <img src="plugins/lampa/docs/lampa.png" width="49%" alt="WERS Lampa">
</p>

<p>
  <img src="plugins/powiew/docs/powiew.png" width="49%" alt="WERS Powiew">
  <img src="plugins/poglos/docs/poglos.png" width="49%" alt="WERS Pogłos">
</p>

![WERS Szlif](plugins/szlif/docs/szlif.png)

## Pobieranie

Gotowe wtyczki są w zakładce [Releases](../../releases). Pobierz `WERS-Windows.zip`, rozpakuj i kliknij dwa razy `zainstaluj_wers.bat`. Potem w DAW uruchom ponowne skanowanie wtyczek.

Paczka zawiera siedem wtyczek: WERS, Barwę, Refren, Docisk, Lampę, Powiew i Pogłos. Szlifu jeszcze w niej nie ma: zbuduj go ze źródeł (niżej) i zainstaluj plikiem `zainstaluj.bat` z folderu `plugins/szlif`.

Wymagania: Windows 10 lub 11 (64-bit) i DAW obsługujący VST3. Rozpoznawanie tekstu w WERS potrzebuje procesora z AVX2 (praktycznie każdy z ostatnich 10 lat). Najlepiej działa w REAPERze, ale wszystkie działają w każdym DAW-ie z VST3.

## WERS

Wtyczka VST3 do miksu wokalu. Ocenia czytelność każdego słowa na pięciu urządzeniach, pokazuje słowa, które giną pod bitem, i naprawia je jednym kliknięciem: podbija spółgłoski w wokalu i wycina miejsce w środku bitu tylko na czas tego słowa.

Jeden plik `WERS.vst3`, trzy role wybierane w oknie wtyczki: Wokal, Bit i Master.

### Instalacja na Windows

1. Rozpakuj cały ZIP. Instalator uruchomiony z wnętrza ZIP-a nie widzi wtyczek i mówi o tym.
2. Kliknij dwa razy `zainstaluj_wers.bat`. Instaluje wszystkie siedem wtyczek do `C:\Program Files\Common Files\VST3`, więc Windows zapyta o zgodę administratora. Na koniec pokazuje, ile wtyczek skopiował, i otwiera ten folder.
3. W DAW uruchom ponowne skanowanie wtyczek.

Instalator szuka folderów `.vst3` obok siebie, w folderze `VST3` obok siebie i w folderze `build` tego projektu. Na komputerze, na którym budujesz, krok `package` w `job.txt` składa paczkę `dist\WERS-Windows.zip`: foldery `.vst3`, `zainstaluj_wers.bat` i `CZYTAJ.txt`.

Możesz też skopiować cały folder `WERS.vst3` tam, gdzie Twój DAW szuka wtyczek. Folder musi zostać w całości, bo w środku jest też program `wers_whisper.exe`, który rozpoznaje tekst.

Tekst piosenki rozpoznaje model mowy (około 550 MB). Wtyczka pyta o jego pobranie przy pierwszym uruchomieniu i zapisuje go w `%APPDATA%\WERS\models`. Bez modelu wszystko działa dalej, tylko zamiast słów widać fragmenty czasu.

### Jak tego używać w REAPERze

1. Dodaj WERS na ślad wokalu lub folder wokalu, najlepiej na końcu łańcucha, zaraz po kompresji i saturacji. Rola Wokal.
2. Dodaj WERS na ślad bitu. Rola Bit. Ślady o nazwach w rodzaju `beat` i `main` dostają właściwą rolę same.
3. W oknie na wokalu kliknij **Przesłuchaj numer** i puść numer od początku do końca. Po zatrzymaniu analiza rusza sama.
4. Wybierz urządzenie u góry. Bursztynowe słowa słabną, koralowe giną. Pasek nad tekstem pokazuje cały numer: im wyższy słupek, tym gorzej słychać słowo. Kliknij słowo albo słupek, żeby zobaczyć przyczynę, korektę i ocenę na każdym urządzeniu. Dwuklik na słowie przewija REAPERa w to miejsce.
5. Kliknij **Napraw słowo** albo **Napraw wszystkie**. **Słuchaj bez napraw** porównuje przed i po, a **Cofnij wszystkie naprawy** wraca do początku.
6. Opcjonalnie dodaj WERS na master, rola Master: LUFS, true peak, symulacja urządzeń i normalizacji Spotify. W renderze symulacja wyłącza się sama.

Jeśli masz gotowy tekst, wklej go w **Tekst numeru**. Wtyczka poprawi nim pisownię rozpoznanych słów.

Moduły w dolnym pasku:

- **Fonem**: osobna obróbka samogłosek, głosek syczących, zwartych i oddechów. Przy zerowych ustawieniach dźwięk przechodzi bez żadnej zmiany.
- **Miejsce**: ile bit ustępuje słowom. Działa tylko w środku stereo, powyżej kicka i subu.
- **Przestrzeń**: delay i pogłos, które chowają się pod słowami i wracają w przerwach.
- **Charakter**: pad z punktami Gloss, Rage, Szept i Drill.
- **Dopasuj do bitu**: jedno kliknięcie ustawia suwaki na podstawie widma i głośności bitu oraz wokalu.

### Co warto wiedzieć

- Ocena słów to szacunek oparty na modelu czytelności mowy ANSI S3.5, a nie pomiar na ludziach. Ufaj uszom, jeśli się z nią nie zgadzają.
- Wtyczka stoi przed suwakiem śladu, więc sama go nie słyszy. W REAPERze odczytuje suwak śladu i folderów nad nim, a oceny zmieniają się od razu, gdy nim poruszysz. W innych DAW-ach ocena zakłada suwaki wokalu i bitu w tej samej pozycji, więc po dużej różnicy między nimi będzie mniej dokładna.
- Po zmianie wokalu wtyczka sama wyłącza naprawy i prosi o ponowne przesłuchanie.
- Całe rozpoznawanie działa na Twoim komputerze. Nagrania nigdzie nie wychodzą.

## WERS Barwa

Saturator, który dodaje gęstość i barwę samogłoskom, a głoski syczące zostawia czyste. Po wyłączeniu maski działa też na bicie i basie. Plik: `WERS Barwa.vst3`.

### Jak tego używać

1. Wstaw Barwę na ślad wokalu. Maska głosek startuje od 100%. Na śladach nazwanych na przykład `beat`, `bit`, `instrumental`, `instr`, `prod`, `master` albo `mix` sama ustawia się na 0%.
2. Podnoś **Drive** w pierwszym paśmie i wybierz charakter. Do 0 dB dźwięk przechodzi bez żadnej zmiany, a różnica narasta płynnie w pierwszych 3 dB suwaka.
3. **Auto poziom** trzyma głośność taką jak na wejściu, więc porównujesz brzmienie, a nie poziom. Działa tam, gdzie trafia barwa, więc to, co maska zostawia czyste, zostaje na swoim poziomie.
4. **Delta** pozwala posłuchać samego tego, co wtyczka dodaje.
5. Jeśli jedno ustawienie nie pasuje do całego dźwięku, wybierz 2 albo 3 **pasma** i przesuń podziały myszą na widmie. Każde pasmo ma własny charakter, Drive i Mix.

### Charaktery

To modele zachowania, a nie kopie konkretnych urządzeń.

- **Lampa:** miękkie nasycenie z drugą harmoniczną, która zależy od poziomu.
- **Taśma:** wysokie tony nasycają się pierwsze.
- **Transformator:** niskie tony nasycają się pierwsze.
- **Tranzystor:** twardsze kolano i nieparzyste harmoniczne.

### Reszta ekranu

- **Widmo:** cienka linia to wejście, jaśniejsza to wyjście, a mięta to miejsca, gdzie wyjście stoi ponad wejściem. Bursztynowy napis ostrzega o przesterze na wyjściu.
- **Barwa na głoskach:** ostatnie 6 sekund. Wysoko są samogłoski, nisko syczące i przerwy.
- **Maska głosek, Ton i Mix** działają tylko na tym, co wtyczka dodaje. Suchy dźwięk zostaje nietknięty.
- **Jakość:** 2x, 4x albo 8x. Więcej to czystsze wysokie tony i większe obciążenie procesora. Zmiana podczas odtwarzania może dać krótki trzask, więc nie da się jej automatyzować. Render używa tej samej jakości co odsłuch.
- **Presety:** fabryczne i własne. Własne leżą w `%APPDATA%\WERS\presets\barwa` jako zwykłe pliki XML, więc można je kopiować. Presety nie zmieniają Jakości, Bypassu, Delty ani Solo.
- **A i B:** dwa zestawy ustawień do porównania, zapisywane w projekcie.

Opóźnienie to około 5 ms i wtyczka zgłasza je do DAW-a. Bypass trzyma to samo opóźnienie.

## WERS Refren

Robi z jednego głosu wiele: dubel, refren, ekipę, chór, głos głęboki albo wysoki, harmonie, szept i efekty. Działa w czasie rzeczywistym i ma 124 gotowe presety w 12 grupach. Syczące zostają w środku, więc nawet szeroki chór nie zamazuje słów.

### Jak tego używać

1. Wstaw wtyczkę bezpośrednio na ślad wokalu.
2. Wybierz grupę po lewej i kliknij kartę presetu. Opis pojawi się po najechaniu na kartę.
3. Dużym suwakiem **Ile** ustaw, ile efektu słychać. Przy zerze zostaje sam głos.
4. Jeśli chcesz coś zmienić, zacznij od rzędu suwaków na dole. **Szerokość** i **Czas** działają na wszystkie warstwy naraz.

Preset nie dotyka **Ile**, **Output**, **Delta** ani **Bypass**, więc przełączanie presetów nie zmienia tego, co już ustawiłeś. Każdy preset jest tak dobrany, żeby przy Ile 100% grał równie głośno jak głos na wejściu.

### Grupy presetów

| Grupa | Co robi |
| --- | --- |
| Dubel | Od ciasnego do szerokiego, mało głosów, bez pogłosu |
| Refren | Szerokie głosy na hook, często z lekkim pogłosem |
| Ekipa | Różne barwy i duże przesunięcia, jak kilka osób |
| Chór | Wiele głosów, duży pogłos, ciszej suchy głos |
| Głęboki | Oktawa w dół, ciemna barwa, sub |
| Wysoki | Oktawa w górę, jasna barwa, głos jak z hyperpopu |
| Harmonie | Kwinty, kwarty i oktawy |
| Ad-liby | Efekty na pojedyncze słowa: telefon, echo, zza ściany |
| Szept | Ten sam tekst szeptem |
| Przester | Ziarno na warstwach, od ciepłej lampy po megafon |
| Efekty | Robot, shimmer, flanger, autopan, kosmos |
| Instrumenty | Te same narzędzia bez maski, do gitary, pada czy bębnów |

Grupy **Ulubione** i **Moje** są twoje. Gwiazdka na karcie dodaje preset do Ulubionych. **Zapisz** tworzy własny preset, który trafia do `%APPDATA%\WERS\presets\refren` jako zwykły plik XML. Gwiazdki leżą obok, w `ulubione.txt`.

### Reszta ekranu

- **Scena:** każdy głos to kropka. W poziomie widać, gdzie stoi, w pionie jego interwał, a jasność mówi, jak głośno gra. Na syczących kropki przygasają, bo maska chowa warstwy. Duża kropka w środku to suchy głos, a bursztynowa oznacza szczyt ponad 0 dBFS.
- **Szczegóły:** zamiast kart pokazują cztery warstwy i całą resztę. Suwak, który przy wybranym źródle nic nie robi, jest przygaszony.
- **Losuj:** rusza szerokość, czas, rozstrojenie, ton, pogłos i echo obecnego brzmienia. Interwały i barwy zostają, więc nic nie wypada ze stroju. Gwiazdka przy nazwie oznacza, że brzmienie odeszło od presetu.
- **Ruch:** głębokość ruchu. Większość presetów nie ma żadnego, więc ruszenie suwaka włącza Autopan. Rodzaj i tempo zmienisz w Szczegółach.
- **Delta:** słychać tylko to, co dodaje wtyczka.
- **Spółgłoski:** ile warstw schodzi z drogi na syczących. W grupie Instrumenty jest na zerze, bo tam nie ma czego chronić.

### Co warto wiedzieć

- Opóźnienie to 30 ms. Host wyrównuje je sam.
- Echo idzie za tempem projektu. Bez tempa przyjmuje 120 BPM.
- Warstwy Głos i Robot potrzebują wysokości głosu, więc na szepcie, oddechu i syczących milkną. Do tego są warstwy Szept i maska.

## Efekty do miksu

Cztery wtyczki do codziennej pracy w miksie. Każda ma własne README z opisem wszystkich pokręteł, presetów i tego, jak działa w środku.

### [WERS Docisk](plugins/docisk)

Kompresor, który nic nie barwi: od przezroczystego wyrównania po mocne, nowoczesne dociśnięcie. Miękkie kolano, zakres, automatyczny powrót, wyprzedzenie, kompresja równoległa, zewnętrzny sidechain z filtrem i miękki clip na wyjściu. Duże okno przewija historię wejścia, wyjścia i redukcji, a próg, ratio i kolano przeciągasz myszą prosto na krzywej. Plik: `WERS Docisk.vst3`.

### [WERS Lampa](plugins/lampa)

Kompresor z charakterem, do wokalu, basu i szyny. Kilka dużych gałek, a czasy ataku i zwolnienia ustawia sam, zależnie od tego, co gra. Dwa charaktery: **Opto**, czyli komórka optyczna, i **Lampa**, czyli wzmacniacz o zmiennym wzmocnieniu. Kolor dokłada harmoniczne lampy i transformatorów, a wskaźnik VU pokazuje redukcję albo poziom. Plik: `WERS Lampa.vst3`.

### [WERS Powiew](plugins/powiew)

Dwa duże pokrętła, **Obecność** i **Powietrze**, rozjaśniają wokal, instrumenty albo cały miks. Każde łączy dynamiczny korektor z ekscyterem, który dorabia górę tam, gdzie nagranie jej nie ma. Detektor patrzy 1,5 ms do przodu i cofa podbicie na sybilantach i talerzach, zanim dotrą do wyjścia. Na zerze sygnał przechodzi próbka w próbkę bez zmian. Plik: `WERS Powiew.vst3`.

### [WERS Pogłos](plugins/poglos)

Algorytmiczny pogłos, gęsty i gładki, bez metalicznego dzwonienia. Osiem algorytmów (Sala, Pokój, Płyta, Komora, Ambient, Katedra, Błysk, Nieliniowy), trzy epoki brzmienia i 60 presetów w dziesięciu grupach. Pokrętło Czas to prawdziwy RT60, sprawdzany w testach na odpowiedzi impulsowej. Bez żadnych nagranych odpowiedzi impulsowych, wszystko liczy sam. Plik: `WERS Poglos.vst3`.

## Mastering

### [WERS Szlif](plugins/szlif)

Cały łańcuch masteringu w jednym oknie, w kolejności, w jakiej ustawia go realizator:
- korektor w środku i bokach, z punktami do przeciągania prosto na widmie i podpowiedzią balansu tonalnego;
- dynamika w trzech pasmach, które sumują się płasko, z solo każdego pasma;
- szerokość stereo i mono bas, przy których suma mono się nie zmienia;
- ciepło i miękki clip liczone przy czterokrotnym nadpróbkowaniu;
- limiter true peak, który nie przepuszcza nic ponad sufit, także między próbkami;
- dither do 16 i 24 bitów.

Głośność mierzy jak serwisy streamingowe (EBU R128): chwilowa, krótka i zintegrowana, zakres LRA i true peak. **Dopasuj do celu** sam ustawia głośność mastera, krok po kroku, aż trafi w −16, −14, −11 albo −9 LUFS. **Porównaj** puszcza oryginał tak samo głośno jak master, więc porównujesz brzmienie, a nie poziom. Plik: `WERS Szlif.vst3`.

## Budowanie ze źródeł

Potrzebne: Visual Studio 2022 z C++, CMake 3.22 lub nowszy, Git.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target WERS_VST3 WersBarwa_VST3 WersRefren_VST3
```

Gotowe wtyczki powstają w `build\plugins\wers\plugin\WERS_artefacts\Release\VST3\WERS.vst3`, `build\plugins\barwa\WersBarwa_artefacts\Release\VST3\WERS Barwa.vst3` i `build\plugins\refren\WersRefren_artefacts\Release\VST3\WERS Refren.vst3`. Skrypt `scripts\build_windows.bat` robi to samo i uruchamia też testy oraz pluginval.

Docisk, Lampa, Powiew, Pogłos i Szlif to osobne projekty CMake w swoich folderach. Korzystają ze wspólnego wyglądu z `libs/ui` i pomocy testowych z `libs/test`. Każdą buduje się tak samo, na przykład Docisk:

```
cd plugins/docisk
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\doc_dsp_tests.exe
build\Release\doc_plugin_tests.exe
```

Gotowa wtyczka jest w `build\WersDocisk_artefacts\Release\VST3`, a `zainstaluj.bat` w folderze wtyczki sam ją tam znajdzie. Nazwy testów każdej wtyczki są w jej README.

Układ repozytorium: `libs/dsp`, `libs/ui` i `libs/test` to wspólna baza serii, a `plugins/wers`, `plugins/barwa` i `plugins/refren` to same wtyczki. Każda z nich powstaje funkcją `wers_add_plugin` z `cmake/WersPlugin.cmake`. Efekty do miksu siedzą w `plugins/docisk`, `plugins/lampa`, `plugins/powiew` i `plugins/poglos`, a mastering w `plugins/szlif`.

## Licencja

Kod jest na licencji [GNU AGPL v3](LICENSE): możesz go używać, zmieniać i rozpowszechniać, pod warunkiem że Twoja wersja też będzie otwarta na tej samej licencji. Wynika to z JUCE 8, które poza licencją komercyjną jest dostępne właśnie na AGPLv3.

Użyte biblioteki: JUCE 8 (AGPLv3), whisper.cpp (MIT), doctest (MIT). Efekty do miksu używają tylko JUCE i własnego kodu. Model mowy to Whisper large-v3-turbo od OpenAI (MIT), pobierany osobno przy pierwszym uruchomieniu. Czcionki Bricolage Grotesque i Instrument Sans są na licencji OFL.
