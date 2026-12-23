# Odluke, kompromisi i ograničenja

## Tok signala
```
OSC 1 ─┐
OSC 2 ─┤ (sync 1>2, ring 2x3)
OSC 3 ─┼─ mixer ─ high-pass ─ Moog / Juno / Hybrid ─ VCA + pan ─┬─ FX: chorus > phaser > delay > reverb ─┬─ volume ─ izlaz
SUB   ─┤          (Direct zaobilazi filter)                     └─ dio signala mimo efekata ──────────────┘
NOISE ─┘
```
Sve do VCA-a postoji 8 puta, po jednom za svaki glas. Efekti su zajednički.

## Gdje je specifikacija bila nejasna ili u sukobu

| Tema | Rješenje |
|---|---|
| Specifikacija traži brušeni metal, a zahtjev jednostavan, čist, tamno petrolej izgled | Urađeno prema zahtjevu. Ćilibarna boja je rezervisana za Glide Motion |
| Priloženi priručnik je za Moog One, a specifikacija pominje Memorymoog | Zvučni cilj je Memorymoog. Iz Moog One priručnika su uzete ideje: miješanje dva filtera, rutiranje po izvoru, serijski / paralelni rad |
| "Master filter", a glasovi su polifoni | Filter postoji po glasu, inače envelope i key tracking ne bi radili polifono |
| Zaseban FX send po izvoru poslije zajedničkog filtera | Svaki glas filtrira dva paralelna puta: ka efektima i mimo njih. Zasićenje filtera se zato računa odvojeno za svaki put |
| Glide Rate: trajanje koraka ili cijelog pokreta | Cijeli pokret. Jedino to se slaže s primjerom "8 nivoa preko 2 takta" |
| Jedan stepenik (Steps = 1) | Skok pravo na krajnji ton |
| Sub i Glide Motion | Sub namjerno ne prati Glide Motion, da bas ostane stabilan |
| Arp "Step Length" pored Rate i Gate | Dužina obrasca, 1-16 koraka. Tu pada i akcenat |
| Sekvencer: "activation" i "rest" | Rest je tišina, Skip izbacuje korak iz obrasca |
| Cilj matrice je efekat, a izvor postoji po glasu | Efekti prate posljednji odsvirani glas |
| Unison | Monofon, svi izabrani glasovi na jednoj noti |
| MPE | Kanal 1 je master, 2-16 note, opseg 48 polutonova. Nema dijeljenja na dvije zone. Arp i sekvencer ne prenose MPE izraz |
| CC mapiranje | CC 1, 11, 64 i 120-127 imaju stalnu ulogu i ne mogu se mapirati |

Iz Juno-60 priručnika: vremena envelope (A od 1 ms, D/R od 2 ms), high-pass ispred VCF-a, polaritet envelope i dva stupnja chorusa.

## Ograničenja
- Filteri i chorus su muzički modeli karaktera, ne simulacija kola. Nisu mjereni prema originalnim instrumentima. Brzine i dubine chorusa nisu iz priručnika, jer ih on ne navodi.
- Fabrički preseti su podešeni prema parametrima i izmjerenoj glasnoći, bez preslušavanja. Očekuj da ćeš neke doraditi po uhu.
- Sinhronizovani delay je ograničen na 4 s. Duže podjele se prepolovljavaju.
- "2x" oversampling važi za 44.1/48 kHz. Na 88.2/96 kHz i više broj se automatski smanjuje.
- Oversampling dodaje oko 0,25 ms kašnjenja i ono se ne prijavljuje hostu.

## Šta je provjereno
Vidi `Tests/`. DSP: tačnost tona, aliasing, envelope, filteri, Glide Motion, matrica, arp, sekvencer, efekti, 44.1-192 kHz, različiti baferi,
nema alokacije memorije u audio niti, svaka kontrola mijenja zvuk. Plugin: čuvanje stanja, preseti, MIDI Learn, učitavanje VST3 u hostu (Linux).
Nije provjereno: build na macOS-u i Windowsu, `auval`, Logic Pro i drugi DAW-ovi.
