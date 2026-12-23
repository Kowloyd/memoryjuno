# MEMORY JUNO

Polifoni softverski sintisajzer u C++17 / JUCE 8: 8 glasova, 3 oscilatora + sub + šum po glasu, Moog / Juno / Hybrid filter,
Glide Motion po oscilatoru, 3 ADSR envelope, matrica modulacije, arpeggiator, sekvencer od 16 koraka i 4 efekta.

Formati: **VST3**, **AU** (samo macOS) i **Standalone**. Isti kod za macOS (Intel + Apple Silicon), Windows x64 i Linux x64.

![Izgled](docs/izgled.png)

Zvučni primjer: `docs/zvucni-primjer.mp3`. Polazna specifikacija: `docs/specifikacija.txt`.

## 1. Kako da dobiješ plugin

### Najlakše: bez instaliranja kompajlera
1. Otvori karticu **Actions** u ovom repozitorijumu.
2. Otvori posljednji uspješan `build` (zelena kvačica).
3. Preuzmi `MemoryJuno-macOS-Universal`, `MemoryJuno-Windows-x64` ili `MemoryJuno-Linux-x64`.

### Na svom računaru
Treba ti CMake 3.22+, Git i kompajler. Prvi build sam preuzima JUCE 8.0.8.

| Sistem | Kompajler |
|---|---|
| macOS | Xcode (jednom pokreni `xcode-select --install`) |
| Windows | Visual Studio 2022, opcija "Desktop development with C++" |
| Linux | GCC 11+ i paketi navedeni u `.github/workflows/build.yml` |

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Rezultat je u `build/MemoryJuno_artefacts/Release/`. Uz `-DMJ_INSTALL=ON` u prvoj komandi plugin se odmah kopira u folder za plugine.
Ako već imaš JUCE: `-DJUCE_DIR_PATH=/putanja/do/JUCE`.

### Gdje ide plugin

| | VST3 | AU |
|---|---|---|
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Windows | `C:\Program Files\Common Files\VST3` | - |
| Linux | `~/.vst3` | - |

Ako macOS blokira preuzeti plugin, jer nije potpisan Apple sertifikatom:

```
xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/MEMORY JUNO.vst3" "$HOME/Library/Audio/Plug-Ins/Components/MEMORY JUNO.component"
codesign --force --deep -s - "$HOME/Library/Audio/Plug-Ins/Components/MEMORY JUNO.component"
```

## 2. Kratko uputstvo

- **Dupli klik** na dugme vraća početnu vrijednost. **Desni klik** otvara MIDI Learn. Vrijednost se vidi dok je miš iznad dugmeta.
- Zatamnjena kontrola u trenutnom režimu nema uticaj (npr. Steps u Smooth režimu).
- **Glide Motion**: *Rate* je trajanje cijelog pokreta. 8 stepenika preko 2 takta u 4/4 = jedan stepenik po četvrtini.
  Pokret kreće od odsvirane note i ide do *Range*.
  - *Note*: kreće s notom. Bez *Retrig* sve note jedne fraze dijele isti pokret.
  - *Bar*: prati poziciju pjesme. *One Shot* čeka početak takta, a uz *Retrig* se ponavlja na taktu.
  - *Free*: teče nezavisno od nota. *One Shot* uz *Retrig* kreće ispočetka s novom frazom.
- **Mixer**: *FX Send* određuje koliko izvora ide kroz efekte. Na 0 % izvor ih zaobilazi. Ispod je ruta: Both / Moog / Juno / Direct (mimo filtera). Razlika Moog / Juno važi u Hybrid režimu.
- **Matrica**: izvor x via x količina -> cilj. Prvi red je već LFO 1 preko mod točka na pitch.
- **Sekvencer**: povuci pitch, velocity i gate. Klik na *Step* mijenja Note / Rest / Tie / Skip. Svaki pritisnuti taster svira sekvencu transponovano, pa rade i akordi.
- Lični preseti su `.mjpreset` fajlovi: macOS `~/Library/Application Support/MEMORY JUNO/Presets`, Windows `%APPDATA%\MEMORY JUNO\Presets`, Linux `~/.config/MEMORY JUNO/Presets`.

## 3. Struktura

| Folder | Sadržaj |
|---|---|
| `Source/Params.h` | Svi parametri i njihovi stalni ID-jevi |
| `Source/dsp/` | Zvuk. Čist C++17, bez JUCE-a i bez zavisnosti od sistema |
| `Source/plugin/` | Host, stanje, preseti i interfejs |
| `Source/FactoryPresets.inc` | 54 originalna preseta |
| `Tests/` | Automatske provjere |

Testovi zvuka: `ctest --test-dir build -C Release`. Dugačka provjera svake kontrole: `MemoryJunoTests --all-controls`.
Odluke, kompromisi i ograničenja: `DIZAJN.md`.

Za ličnu upotrebu. MEMORY JUNO nije proizvod niti emulacija kompanija Moog ili Roland. JUCE ima svoju licencu (AGPLv3 ili komercijalna), važnu ako ikad budeš dijelio plugin.
