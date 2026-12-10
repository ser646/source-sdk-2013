# Sixes — wskazówki projektu (Source SDK 2013, gałąź `sixes/dev`)

Projekt **Sixes** to mod 6v6 TF2 z wymuszaniem lineup (2×Scout, 2×Soldier, 1×Demoman, 1×Medic),
konfigami w stylu ETF2L i whitelistą. Testowa mapa: `cp_granary`, rozgrywka LAN na jednej maszynie.

## Zasady twarde
- **Test najpierw commit dopiero po zweryfikowaniu** na żywo — nigdy nie committing „na słowo".
- NIGDY nie commitować: `game/mod_tf/maps/cp_granary.bsp` oraz `opencode.json`.
- Gałąź pracy: `sixes/dev`. Zawsze `git status` przed commitem.

## Budowanie i gra
- Build Release: `C:\Users\ser646\Desktop\Projekty\Sixes\tools\build.ps1` (katalog nadrzędny repo).
- **Przed buildem ubij grę**: `Stop-Process -Name mod_tf_win64 -Force` (zablokowany exe = fail).
- Uruchomienie z regułami Sixes: z working dir `game\`:
  `mod_tf_win64.exe -allowdebug -condebug +exec sixes_6v6.cfg +map cp_granary`
  (`-condebug` ZAWSZE — bez niego `console.log` jest myląco stary).

## Sterowanie komputerem (MCP computer-use)
Szczegóły: **`INSTRUKCJA.md`** w tym katalogu (narzędzia, snippet focus, pułapki, checklista).
Najważniejsze skróty:
- Narzędzia `computer-use` tylko przez Code Mode `execute`: `tools["computer-use"].computer_*`.
- Współrzędne = piksele wirtualnego pulpitu; monitor 0 = 1920×1080 @ 100% → screenshot mapuje 1:1.
- TF2 nie ma UIA i **OCR MCP nie jest zainstalowany** → lokalizuj UI wizualnie ze zrzutów, nie przez `find_text`/`ui_tree`.
- Focus lock (OpenCode na wierzchu): obejście Alt-tap + AttachThreadInput (snippet w INSTRUKCJA.md) lub poproś usera o Alt+Tab.
- **Nie maksymalizuj okna TF2** — psuje layout i hitboxy przycisków; klikaj tylko po świeżym zrzucie i zweryfikuj efekt kolejnym zrzutem („done" ≠ sukces).

## Weryfikacja serwera moda
- Logi: `game\mod_tf\console.log` (z `-condebug`) — jedyny kanał diagnostyczny.
- Dump `sixes_dump.txt` + komendy bot-test (`sixes_spawn_bots`, `sixes_dump_trigger`,
  `sixes_diag_*`) zostały usunięte ze źródła po weryfikacji Patch #1 — nie przywracać bez potrzeby.