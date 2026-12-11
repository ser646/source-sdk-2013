# Sixes — przekazanie pracy (stan na 2026-12-11)

Gałąź: `sixes/dev`. ostatni commit przed tym dokumentem: `1df1c2b1` (Patch #1).
Ten commit = Patch #4 (Role Lobby) jako **WIP — weryfikacja renderowania otwarta**.

Uwaga konfiguracyjna: `sixes_base.cfg` włącza wbudowany turniejowy ready-up, a `sixes_6v6.cfg` wymaga sześciu gotowych graczy na każdej drużynie. `sixes_6v6.cfg` nadal celowo nie włącza `sixes_enabled 1`: egzekwowanie ról pozostaje wyłączone w domyślnym cfg, dopóki lobby nie przejdzie testu renderowania na żywo — w przeciwnym razie gracze mogliby zostać zablokowani bez widocznego UI.

Patch #13 dodaje bramkę pierwszego startu: gdy `sixes_enabled` i ready mode są aktywne, `CTFGameRules::BHavePlayers()` wymaga wszystkich 12 slotów ról, ready obu drużyn i odliczania. HUD oraz `tournament_player_readystate` obsługują wtedy również `GR_STATE_PREGAME`. Patch #14 dodatkowo sprawdza, czy każdy właściciel slotu nadal należy do właściwej drużyny i ma klasę wynikającą z roli. Zmiany pozostają nieprzetestowane lokalnie; nie włączaj `sixes_enabled` w cfg przed potwierdzeniem renderowania lobby i pełnym buildem.

## Aktualizacja postępu — audyt 2026-12-11

Nowsze zmiany są prowadzone jako zależne PR-y Draft, nie jako gotowe/zweryfikowane
funkcje. Aktualny łańcuch po wcześniejszych PR #9/#10:

- PR #11 / Patch #15: ponowny wybór już posiadanej roli naprawia rozjazd klasy.
- PR #12 / Patch #16: egzekwowanie klasy również w serwerowym
  `HandleCommand_JoinClass()`, w tym ponowna walidacja po override pojedynków.
- PR #13 / Patch #17: kompletny skład i zgodność rola/klasa są wymagane również
  przy ready-up między rundami; disconnect anuluje stare odliczanie.
- PR #14 / Patch #18: dołączanie do RED/BLU odbywa się wyłącznie przez wybór roli,
  zmiany drużyny w aktywnej rundzie są blokowane, a autobalans wyłączony w Sixes.
- PR #16 / Patch #20: druga rola Scouta ma kanoniczną nazwę **Pocket Scout**
  i identyfikator `pocket_scout`; stare `combo_scout` pozostaje aliasem.
- PR #17 / Patch #21: bramka pierwszego startu fail-closed, jeśli tournament ready mode jest wyłączony; GC shortcut nie omija wymagań, a walidacja slotów jest ograniczona do `GAME_DLL`.

PR #15 został zamknięty jako nieaktualna gałąź po aktualizacji PR #14; jego zmiany
zostały przeniesione na aktualną bazę do PR #16.

**Ważne:** żaden z tych PR-ów nie ma jeszcze potwierdzonego lokalnego builda ani
testu live. GitHub Actions nie zwrócił workflow dla commitów. Problem widoczności
Role Lobby opisany poniżej pozostaje otwarty i blokuje włączenie
`sixes_enabled 1` w domyślnej konfiguracji. Nie należy traktować samych logów
VGUI o Paint/Visible jako potwierdzenia, że panel faktycznie renderuje piksele.

## Aktualizacja postępu — audyt 2026-12-11 (PR #18–19)

- PR #18 / Patch #22: blokada wymuszonych zmian drużyny przez
  `CTFPlayer::ForceChangeTeam()`; zabezpiecza ścieżkę serwerową/admina,
  która omija `HandleCommand_JoinTeam()`.
- PR #19 / Patch #23: Sixes wymaga dwunastu ludzi; bot nie może wybrać roli ani
  zostać zaakceptowany w walidacji składu przed pierwszym startem i między rundami.

Dodatkowo sprawdzono whitelistę `game/mod_tf/cfg/sixes_whitelist.txt` względem
bieżącego ETF2L 6v6 Winter 2026 na whitelist.tf: ID 20077, wygenerowana
2026-12-06. Ścieżka `mp_tournament_whitelist "cfg/sixes_whitelist.txt"` w
`sixes_6v6.cfg` odpowiada lokalizacji pliku w `game/mod_tf/cfg`. Nie zmieniano
listy przed porównaniem; jej pochodzenie i identyfikator są potwierdzone.

PR #18–19 są Draft i wymagają kompilacji oraz testów w grze. Brak lokalnego builda
i brak workflow runs pozostają bez zmian.

## Co jest gotowe i zweryfikowane

- **Patch #1/#2/#3** (commitowane wcześniej): egzekwowanie lineupu 6v6 serwerowo
  (2×Scout, 2×Soldier, 1×Demoman, 1×Medic), mirror client-side, konfigi meczowe
  (`game/mod_tf/cfg/sixes_*.cfg` — trackowane w gicie), whitelist.
- **Patch #4 — logika serwera** (zweryfikowane na żywo przez console.log):
  handler `team_ui_setup` w `src/game/server/tf/tf_player.cpp` odbiera
  `sixes_enabled=1`, żąda `PANEL_SIXES_LOBBY` i pomija vanilla ścieżkę.
  Gdy `sixes_enabled=0`, vanilla menu drużyn pozostaje bez zmian.
- **Patch #4 — panel kliencki** (`src/game/client/tf/vgui/tf_sixeslobby.cpp/.h`,
  `src/game/shared/tf/sixes_roles.h`, wpis w `viewport_panel_names.h` +
  `tf_viewport.cpp`): budowa kontrolek, paleta, auto-centrowanie, obsługa kliknięć
  role/obserwator, auto-zamknięcie po przyznaniu drużyny — **cała logika działa**
  (potwierdzone breadcrumb-ami: panel tickowany ~60 fps, kontrolki widoczne).

## Otwarty problem (DO ROZWIAZENIA) — niewidoczny panel lobby

Panel istnieje logicznie i się „maluje", ale **na ekranie go nie widać**:

- vgui raportuje: `ShowPanel(1)` → pozycja (425,110), rozmiar 430×500, `vis=1`,
  wszystkie kontrolki alive (`hdr/stat/role buttons`), ticki `Update()` co klatkę,
  wywołania `Paint()` co klatkę;
- mimo testowego czerwonego tła (`SetBgColor(255,0,0)`) i surowego
  `DrawFilledRect` na ISurface — **zero pikseli panelu na screenie** (zrzuty ekranu).

Hipotezy do sprawdzenia:
1. Panel był zwykłym child-frame viewportu, a nie popupem. Stockowy `CTFClassMenu`
   jawnie wywołuje `MakePopup()`; Patch #10 przenosi lobby na tę samą warstwę
   popup. To jest hipoteza do potwierdzenia zrzutem ekranu, nie uznany jeszcze fix.
2. Rodzic panelu (viewport) ma stan, w którym jego descendants są wykluczone z
   kompozytowania, mimo że `Paint()` się woła.

Jak diagnozować: dodać tymczasowe `ConMsg` breadcrumb-y (były usunięte przed tym
commit-em — patrz historia commita WIP; pełny zestaw był w `tf_sixeslobby.cpp`:
ApplySchemeSettings / Paint z parent+children / Update tick / ShowPanel / state
dump kontrolki / OnCommand) oraz testowe `kPanelBg(255,0,0)` + `DrawFilledRect`.
Diagnostics zostały świadomie usunięte, bo kod ma być czysty dla odbiorcy.

## Jak budować i uruchamiać

- Build Release: **`..\tools\build.ps1`** (katalog nadrzędny repo!):
  `powershell -ExecutionPolicy Bypass -File ..\tools\build.ps1`
  Przed buildem ubij grę: `Stop-Process -Name mod_tf_win64 -Force`.
- Uruchomienie LAN z regułami Sixes (z working dir `game\`):
  `mod_tf_win64.exe -allowdebug -condebug +exec sixes_6v6.cfg +map cp_granary`
  (`-condebug` ZAWSZE — bez niego console.log jest myląco stary).
- Logi: `game\mod_tf\console.log`. Testowa mapa: `cp_granary` (nie commitowana!).

## Dokumentacja w repo

- `docs/role-selection-design.md` — pełny projekt wyboru ról/matchmakingu.
- `PLAN_ROLE_LOBBY.md` — plan przebudowy menu drużyny na lobby (propozycja).
- `AGENTS.md`, `INSTRUKCJA.md` — instrukcje operacyjne dla agenta AI (OpenCode);
  przy pracy ręcznej częściowo irrelevantne, ale zawierają wartościowe pułapki
  TF2/vgui (np. „nie maksymalizuj okna", `-condebug`).

## Zasady twarde (z AGENTS.md)

- NIGDY commitować: `game/mod_tf/maps/cp_granary.bsp` oraz `opencode.json`
  (są w `.gitignore` — zweryfikowane `git check-ignore`).
- Test na żywo przed commitem; „done ≠ sukces" — zawsze weryfikacja zrzutem/logiem.

## Czego NIE ma w repo (świadomie usunięte przy przekazaniu)

- `hk3.exe` — scratch logger klawiatury (SetWindowsHookEx), śmieci debugowe.
- `tools/sixes_live_verify.ps1` — martwy harness Patch #3 (brakował pliku
  `listenserver_gateon.bak`). Jeśli ktoś potrzebuje live-verify: napisać od nowa
  na kanale console.log (tam jest wzorzec w historii).

## Pierwsze kroki dla odbiorcy

1. `..\tools\build.ps1`, uruchom gry z `-condebug +exec sixes_6v6.cfg +map cp_granary`.
2. Przeklikaj MOTD/poradniki TF2 (KONTYNUUJ ×2) — potem sprawdz, czy pojawia się
   lobby ról; jeśli nie, odpal sekcję „Otwarty problem" powyżej.
3. Rozwiąż renderowanie, usuń ewentualne diagnostic-i, przetestuj pełny flow
   (wybór roli → przyznanie slotu → auto-zamknięcie panelu), Commit.