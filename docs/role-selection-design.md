# Sixes — Role Selection & Lobby: audyt i projekt techniczny (Patch #2)

Status: **Dokument projektowy** — bez zmian w kodzie gry.
Data: 2026-12-10. Podstawa: commit `1df1c2b1` na `sixes/dev`, build Release zweryfikowany sanity-runem.

Konwencja odniesień: `plik:linie` — wszystkie pozycje zweryfikowane odczytem kodu w tym repo
na gałęzi `sixes/dev`. Sekcje oznaczone F = potwierdzone fakty, H = hipotezy, D = decyzje projektowe, Q = otwarte pytania.

---

## 1. Potwierdzone fakty (audyt kodu)

### 1.1 Klient — flow dołączania i menu

| # | Fakt | Gdzie |
|---|---|---|
| F1 | Po zakończeniu briefingu/intro (`CTFIntroMenu::OnTick`, gałąź `INTRO_CONTINUE`): gracz `TEAM_UNASSIGNED` → klient wysyła komendę `team_ui_setup`; gracz na drużynie bez klasy → otwiera `PANEL_CLASS_RED/BLUE`. | `src/game/client/tf/vgui/tf_intromenu.cpp:168-217` |
| F2 | Rejestracja paneli: `TFViewport::CreatePanelByName` mapuje nazwy na klasy (`PANEL_TEAM`→`CTFTeamMenu`, `PANEL_CLASS_RED/BLUE`→`CTFClassMenu_Red/Blue`, `PANEL_INTRO`→`CTFIntroMenu`); rejestracja w `CreateDefaultPanels`. Nowy panel dodaje się w tych dwóch funkcjach. | `src/game/client/tf/vgui/tf_viewport.cpp:295-372` (mapowanie), `:374-395` (rejestracja) |
| F3 | Nazwy paneli to stałe: `PANEL_TEAM "team"`, `PANEL_INTRO "intro"`; `PANEL_CLASS_RED/BLUE` w shared defs. Nowa nazwa (`PANEL_SIXES_LOBBY`) wystarczy jako stała w jednym z tych plików. | `src/game/shared/viewport_panel_names.h:21,33`; `src/game/shared/tf/tf_shareddefs.h:163` |
| F4 | Klik przycisku drużyny → `CTFTeamMenu::OnCommand`: parsuje `"jointeam red|blue"`, blokuje wyłączone drużyny (m.in. mirror capu Sixes z Patch #1), wysyła komendę do serwera przez `engine->ClientCmd`. SPACE → `"jointeam auto"`. Panel jest `CGameEventListener` — wzorzec nasłuchiwania eventów już obecny. | `src/game/client/tf/vgui/tf_teammenu.cpp:615-665`, `:504-512`, `:811-826`; klasa: `tf_teammenu.h:57` |
| F5 | Wybór klasy → `CTFClassMenu::Go()`: mirror-check `CanPlayerChooseClass` (odrzucenie lokalne, gdy pełno), potem `joinclass <nazwa>` do serwera. Zamknięcie menu wysyła `menuclosed`. | `src/game/client/tf/vgui/tf_classmenu.cpp:1216-1275`, `:1199-1200` |
| F6 | Konsolowe `changeteam`/`changeclass` otwierają te panele (gaty `CanShowTeamMenu`/`CanShowClassMenu`). | `src/game/client/tf/vgui/tf_viewport.cpp:127-146`, `:148+` |

### 1.2 Serwer — autorytet i egzekwowanie

| # | Fakt | Gdzie |
|---|---|---|
| F7 | Dyspozytor komend klienta: `CTFPlayer::OnClientCommand`. Obsługiwane m.in.: `jointeam` (rate-limit 2 s), `joinclass` (0,5 s), `team_ui_setup`, `show_motd`, `closedwelcomemenu`, `spectate`. | `src/game/server/tf/tf_player.cpp:7386-7411` (jointeam/jointeam_nomenus), `:7450-7466` (joinclass), `:8030-8034` (spectate) |
| F8 | **Punkty decyzyjne auto-open** — serwer sam decyduje, który panel pcha klientowi; są trzy i mają identyczną strukturę (`ShouldForceAutoTeam()` → ChangeTeam+panel klasy; else → `ShowViewPortPanel(PANEL_TEAM)`): `team_ui_setup`, `show_motd`, `closedwelcomemenu`. To tu w trybie Sixes wstrzykniemy własny panel. | `tf_player.cpp:8035-8055`, `:7809-7837`, `:7412-7449` |
| F9 | `HandleCommand_JoinTeam` (gałąź zmiany drużyny): ten sam team → return; check Highlander; **check capu Sixes** (pełna drużyna → `ShowViewPortPanel(PANEL_TEAM)` i return); check unbalance; `ChangeTeam(iTeam,…)`; na końcu pcha `PANEL_CLASS_RED/BLUE`. | `tf_player.cpp:6254+` (definicja), `:6449-6497` (checki i push paneli) |
| F10 | `GetAutoTeam` zachowuje normalny balans liczby graczy i egzekwuje `sixes_max_per_team` przez `SixesResolveJoinTeam`. Następnie `SixesResolveRoleTeam` sprawdza dostępność wybranej roli na preferowanej drużynie i w razie potrzeby próbuje drugą — zgodnie z UI, które pokazuje rolę jako dostępną, jeśli wolny slot ma choć jedna drużyna. | `tf_player.cpp`: `SixesResolveJoinTeam`, `SixesResolveRoleTeam`, `SixesTrySelectRole` |
| F11 | **`IsCompetitiveMode()` = metadane meczu ze Steam GC** (`MATCH_TYPE_COMPETITIVE/CASUAL`) — na zwykłym serwerze LAN zwraca `false`. Zweryfikowane live: w naszym przebiegu pokazało się menu drużyn, więc auto-team nie był wymuszany. **Nie można tego cvara/mode'a używać jako bramy Sixes.** | `src/game/shared/tf/tf_gamerules.cpp:2249-2259` |
| F12 | `HandleCommand_JoinClass`: guardy (UNASSIGNED, tryby),解析 nazwy klasy, **egzekwowanie `CanPlayerChooseClass`** (nieudany wybór → ponowne otwarcie panelu klasy); sukces → `SetDesiredPlayerClassIndex(iClass)` + zeventowane `"player_changeclass"` (replicated — wzorzec sync). | `tf_player.cpp:6781-6955` (guard/解析/check `:6908-6912`; set+event `:6996-7004`) |
| F13 | Limity klas: `GetClassLimit(iClass)` (tournament/passtime → cvar-y per klasa; Highlander → 1) i `CanPlayerChooseClass` (liczy graczy danej klasy w drużynie vs limit). Wołane z: serwera (`joinclass`), botów (`CanBotChooseClass`) i klienta (mirror, F5). | `tf_gamerules.cpp:17666-17695`, `:17709-17766`, `:17829+`; klient `tf_classmenu.cpp:1223` |

### 1.3 Patch #1 — punkty integracji (nie ruszać, rozszerzać)

| # | Fakt | Gdzie |
|---|---|---|
| F14 | CVar `sixes_max_per_team` (`FCVAR_REPLICATED|NOTIFY`, domyślnie 0 = wyłączone) + getter; static `SixesResolveJoinTeam` (wola → druga drużyna → spectator); client-mirror capu w menu drużyn. | `tf_gamerules.cpp:826`, `:17701-17704`; `tf_player.cpp:6012-6033`; `tf_teammenu.cpp:811-826` |
| F15 | Respawn używa `GetDesiredPlayerClassIndex`; `TF_CLASS_UNDEFINED` = brak spawnu dopóki gracz nie wybierze klasy (arena wymusza `"random"` przez `HandleCommand_JoinClass("random", false)`). Ścieżka „server ustawia klasę" istnieje i jest przetestowana. | `tf_player.cpp:14635-14647` (arena random), `:6996+` (set desired class) |
| F16 | Konfiguraty: `mp_tournament 1` + stopwatch; limity klas 2/2/1/1 i reszta 0; whitelist. Whitelist egzekwowany serwerowo w trybie tournament. | `game/mod_tf/cfg/sixes_base.cfg:32-34`; `sixes_6v6.cfg:12,15-23` |
| F17 | Mechanizmy ready-state istnieją w gamerules (`SetTeamReadyState` itp.), ale są użyte ścieżkami arena queue / MvM; przebieg CP LAN na `mp_tournament 1` startuje po briefing **bez** bramki gotowości (obserwacja z live-run). Do potwierdzenia przed Patch #7. | `tf_gamerules.cpp:3044-3045`, `:3201-3202`; obserwacja sanity-run 2026-12-10 |

### 1.4 Korekta wcześniejszego założenia

Wcześniej (w `PLAN_ROLE_LOBBY.md` i notatce sesyjnej) pojawiało się założenie, że ten build
„nie używa ekranu drzwi drużyn". Audyt to wyjaśnia: **ekran wyboru drużyny istnieje** — to
panel `PANEL_TEAM` klasy `CTFTeamMenu`, otwierany **automatycznie przez serwer** z trzech
punktów (F8) po `team_ui_setup`/po MOTD/po zamknięciu menu powitalnego. Wybór klasy to osobny
panel `PANEL_CLASS_RED/BLUE` pushowany po udanym `ChangeTeam` (F9, F12). Nowy lobby zastępuje
dokładnie te punkty pushowania w trybie Sixes — nie trzeba nikogo „przechwytywać" na siłę.

---

## 2. Hipotezy (do potwierdzenia implementacją/testem)

| # | Hipoteza | Jak zweryfikujemy |
|---|---|---|
| H1 | Komendy user (`jointeam`, `joinclass`) docierają do serwera także na serwerze dedykowanym tym samym kanałem co LAN host (bo to user commands, nie lokalne wywołania). | Test later na `srcds`; dla MVP lan-host bez ryzyka. |
| H2 | Game events (`player_changeclass` i podobne) są replikowane klientom na żywo — więc event lobby użyje tego samego mechanismu sync. | Wzorzec już działa (F12/F4); potwierdzić przy pierwszym evencie `sixes_*`. |
| H3 | `ShowViewPortPanel` z serwera otwiera panel u konkretnego klienta po push-u — więc „serwer decyduje który panel" jest realne. | Dowód: F8/F9 w praktyce (menu drużyn otworzyło się samo w live-ranie). |
| H4 | Stan ról można utrzymywać jako tablicę slotów na serwerze i nie potrzebować replikowanych pól `CTFTeam`/player resource dla MVP. | Implementacja + test scenariuszy 3/5 z §11 planu. |

---

## 3. Model ról (zgodny z briefem §3)

Rola ≠ klasa. Sześć stabilnych identyfikatorów, każda rola ma dokładnie **1 miejsce na drużynę**:

| ID roli | Nazwa (PL/EN) | Klasa TF2 | Slotów/drużynę |
|---|---|---|---:|
| `flank_scout` | Flank Scout / Flank Scout | `TF_CLASS_SCOUT` | 1 |
| `pocket_scout` | Pocket Scout / Pocket Scout | `TF_CLASS_SCOUT` | 1 |
| `pocket_soldier` | Pocket Soldier / Pocket Soldier | `TF_CLASS_SOLDIER` | 1 |
| `roamer` | Roamer / Roamer | `TF_CLASS_SOLDIER` | 1 |
| `demoman` | Demoman / Demoman | `TF_CLASS_DEMOMAN` | 1 |
| `medic` | Medic / Medic | `TF_CLASS_MEDIC` | 1 |

Razem: 6 slotów/drużynę × 2 drużyny = 12 graczy — zgodne z `sixes_max_per_team = 6`.

**Spójność z limitami klas (wymuszona przy starcie):** suma ról na klasę musi równać
`tf_tournament_classlimit_*`: Scout 1+1=2 ✓, Soldier 1+1=2 ✓, Demoman 1 ✓, Medic 1 ✓.
Walidator (`SixesRoles_ValidateConsistency`) uruchamiany przy ładowaniu reguł — niespójność =
błąd w logu + wyłączenie trybu Sixes (fail-safe, nie crash).

**Struktura danych (shared header `src/game/shared/tf/sixes_roles.h`):** tablica definicji
{id, nazwa PL/EN, klasa, sloty} + opis roli dla UI. Serwer trzyma stan obsadzenia jako
tablicę `[TF_TEAM_COUNT][role] = userid lub -1`; reinicjalizacja przy reconnect/disconnect
(gwarancja: disconnect zwalnia slot, brak duplikatów — brief §10 pkt 7-8).

**Role nie są hardcode'owane w UI** — panel czyta tablicę definicji; dodanie roli flex/offclass
w przyszłości = nowe entry + walidator. To odpowiada wymaganiu rozszerzalności (alternatywne role,
preferencje, grupy) bez budowania matchmakingu teraz.

---

## 4. Proponowana architektura (role selection + lobby)

**Brama trybu.** Jednym źródłem prawdy o trybie Sixes zostaje `sixes_max_per_team > 0`
(CVar z Patch #1 — replikowany, domyślnie 0 = wyłączone). Brak nowego „flag-mode” cvara w v1.
Każda nowa ścieżka kodu sprawdza najpierw tę bramę → inne tryby nie widzą żadnych zmian.

### 4.1 Przepływ danych (v1)

```
Klient                                            Serwer
------                                           ------
[po briefing-u]        -- user cmd ------------>  OnClientCommand (F7)
                                                 └─ Sixes + UNASSIGNED → push PANEL_SIXES_LOBBY
PANEL_SIXES_LOBBY ◄----- ShowViewPortPanel        (te same punkty co F8)
[klik w rolę]          -- user cmd ------------>  sixes_select_role <id>
                                                 ├─ walidacja: slot wolny? faza OK?
                                                 ├─ wybór teamu (D4) → ChangeTeam
                                                 ├─ SetDesiredPlayerClassIndex(klasa z roli)  (F15)
                                                 └─ broadcast event stanu lobby             (D5)
odświeżenie widoku ◄---- replikowany game event   (H2)
[READY / start]        -- user cmd ------------>  sixes_ready <0|1>, sixes_start_match
```

### 4.2 Serwer — planowane punkty zmian

| # | Miejsce | Zmiana | Oparcie |
|---|---|---|---|
| S1 | `CTFPlayer::OnClientCommand` (`tf_player.cpp:7386+`) | nowe handlery: `sixes_select_role`, `sixes_ready`, `sixes_start_match`; w fazie lobby Sixes ignoruj klasyczne `jointeam`/`joinclass` (log + brak akcji) — D2 | F7 |
| S2 | punkty auto-open F8 (`team_ui_setup` ~8035, `show_motd` ~7809, `closedwelcomemenu` ~7412) | w trybie Sixes i gdy gracz UNASSIGNED → pchnij `PANEL_SIXES_LOBBY` zamiast `PANEL_TEAM` | F8 |
| S3 | `HandleCommand_JoinTeam` (~6254), `HandleCommand_JoinClass` (~6781) | w fazie lobby odrzuć wywołania klienckie (log); logika capu Sixes z Patch #1 zostaje jako druga linia obrony | F9, F14 |
| S4 | `CTFGameRules` (nowy stan) | tablica obsadzenia `[team][role] → userid`; init/reset przy dołączeniu i rozłączeniu gracza; walidator spójności z limitami klas przy starcie reguł | §3, Q1 |
| S5 | przypisanie roli | waliduj wolny slot → wybierz team (D4) → `ChangeTeam` → `SetDesiredPlayerClassIndex(klasa z roli)` — ścieżka „serwer ustawia klasę” zweryfikowana | F12, F15 |
| S6 | broadcast stanu | replikowany game event po każdej zmianie obsadzenia; pełny stan (mały: 12 slotów) | D5, H2, Q5 |

### 4.3 Klient — planowane punkty zmian

| # | Miejsce | Zmiana | Oparcie |
|---|---|---|---|
| C1 | nowa stała nazwy + pliki | `PANEL_SIXES_LOBBY` (jedna stała) i klasa `CSixesLobbyMenu` w `src/game/client/tf/vgui/` | F3 |
| C2 | `tf_viewport.cpp` | rejestracja w **dwóch** zweryfikowanych miejscach: mapowanie `CreatePanelByName` i `CreateDefaultPanels` | F2 |
| C3 | klasa panelu | dziedziczy po wzorcu paneli z nasłuchiwaniem (`CGameEventListener`) — odświeża sloty po evencie stanu | F4 |
| C4 | wysyłanie wyborów | user commands przez ten sam mechanizm co menu drużyna/klasa (`engine->ClientCmd` / `ServerCmd`) | F4, F5 |

### 4.4 Synchronizacja stanu — rozważane opcje

| Opcja | Opis | Werdykt v1 |
|---|---|---|
| O1 | Replikowany game event z **pełnym stanem** (obsadzenie wszystkich 12 slotów + gotowość), broadcast po każdej zmianie | ✅ wybrane (D5): jedna wiadomość ogarnia całość, rozłączenia proste, finalna spójność (R2) |
| O2 | Replikowane sendprop-y per gracz na `CTFPlayer` (np. `m_iSixesRole`) + pole gotowości | odłożone: większa powierzchnia protokołu, stan rozproszony na dwa źródła; wrócić tylko jeśli O1 zawiedzie testami |

---

## 5. Przypisanie RED/BLU (v1)

Algorytm `SixesAssignTeamForRole(pPlayer, roleId)`:

1. **Zliczaj graczy przypisanych** do drużyny (aktywni w grze; spectatorzy i UNASSIGNED wykluczeni —
   nie liczą się do momentu pierwszego przypisania).
2. Drużyna z **mniejszą liczbą** graczy wygrywa; remis → **zmienność** (kolejny gracz dostaje
   drużynę przeciwną niż ostatnio przydzielona w tej „fali”), żeby uniknąć ping-pongu i być deterministycznym.
3. Klasy nie wymagają osobnego checku: każda rola mapuje na jedną klasę, a suma ról na klasę = limit
   (§3), więc kompletne rostery automatycznie przechodzą `CanPlayerChooseClass`. Walidator i tak
   uruchamia się przed przyznaniem — fail-safe.
4. **Brak ręcznego wyboru drużyny w v1** — nadpisanie przez hosta to Patch #6 (brief).

**Zmiana roli w trakcie (atomowa zamiana):** sekwencja: walidacja wolności nowego slotu → przyznaj
nowy slot + `ChangeTeam`/ustaw klasę → dopiero potem zwolnij stary slot. Błąd na którymkolwiek
kroku = zero zmian stanu (nie tracimy obu slotów).

**Rozłączenie:** hook w ścieżce sprzątania zwalnia slot (dokładny punkt hooka — Q1, audyt przed
Patch #3). Slot pozostaje pusty; **brak auto-przypisania po rozłączeniu w trakcie meczu** — polityka
to otwarte pytanie Q4.

---

## 6. Propozycja UI (lobby)

Jeden nowy panel, dwie kolumny drużyn, sześć wierszy na drużynę:

```
┌────────────── SIXES LOBBY ──────────────┐
│  RED                  │  BLU            │
│  [Scout]   Player1    │  [Scout]   —    │
│  [Soldier] Player2    │  [Soldier] —    │
│  [Demo]     —         │  [Demo]    —    │
│  [Medic]    —         │  [Medic]   —    │
│  …                    │  …               │
│  Gotowi: 3/6          │  Gotowi: 5/6    │
│  [ Start match ]  (tylko host)          │
└─────────────────────────────────────────┘
```

Mapowanie na zweryfikowane mechanizmy (bez wymyślania nowych):

- **otwarcie** = push serwera w punktach F8 — klient nic nie „przechwytuje”;
- **odświeżanie** = `CGameEventListener` na evencie stanu (F4);
- **wysyłanie** = user commands (`sixes_select_role` itd.) tymi samymi wywołaniami co dotychczasowe menu;
- **ikony/portrety klas** = zasoby istniejących menu klasy, renderowane z definicji roli.

Lokalizacja: v1 bierze literały nazw ról z tablicy definicji (`sixes_roles.h`, §3) — zero zależności
od plików resource/tokenów (patrz R4).

---

## 7. Plan testów (wg briefu §11)

Ograniczenia środowiska: jedna maszyna; dwa egzemplarze gry wymagają potwierdzenia (Q6);
syntetyczne F-klawisze nie docierają do silnika; brak UIA/OCR → weryfikacja ze zrzutów ekranu
oraz `console.log` (uruchomienie **zawsze** z `-condebug`).

| # | Scenariusz | Oczekiwany rezultat |
|---|---|---|
| T1 | Dwóch klientów dołącza, briefing zakończony | Nie pojawia się automatycznie `PANEL_TEAM` ani menu klasy — pojawia się lobby Sixes (punkty F8 przekierowane) |
| T2 | Obaj wybierają role | Serwer przypisuje drużyny (mniejsza liczba / remis-zmienność), klasa zgodna z rolą, spawn działa |
| T3 | Drugi klient próbuje tej samej roli, której slot na RED już zajęty | Odrzucenie: komunikat/brak zmian; rola wolna na BLU → przyznanie tam |
| T4 | Gracz zmienia rolę (np. medic → roamer) | Zamiana atomowa: stary slot zwolniony, nowy zajęty, brak duplikatów, klasa zmieniona |
| T5 | Klient rozłącza się | Slot zwolniony; pozostałe klienta widzą pustą pozycję po odświeżeniu |
| T6 | W fazie lobby client wysyła `jointeam red` / `joinclass scout` z konsoli | Ignorowane + wpis w logu (D2) |
| T7 | Kompletne rostery 6/6 vs kompletny roster 5/6 | Start meczu tylko przy pełnych rosterach (bramka startu — Patch #7, szczegóły w Q3) |
| T8 | Regresja: uruchomienie **bez** cfg Sixes | Klasyczne menu drużyna/klasa działa dokładnie jak przed; Patch #1 nietknięty gdy `sixes_max_per_team > 0` bez nowych ścieżek UI poza bramą Sixes |

Uwaga do T7: pełny roster 12 osób na jednej maszynie wymaga Q6 (dwa egzemplarze + boty);
do czasu alternatywnie — testy logiką serwera przez konsolę hosta po Patch #5/#6.

---

## 8. Ryzyka

| # | Ryzyko | Waga | Łagodzenie |
|---|---|---|---|
| R1 | kanał komend user na serwerze dedykowanym (H1) | niska dla MVP LAN | MVP tylko lan-host; weryfikacja na `srcds` przed rozruszaniem online |
| R2 | replikacja/kolejność eventów przy masowych reconnectach | średnia | O1 = pełny stan po każdej zmianie → samokorekta (finalna spójność) |
| R3 | regresja innych trybów (Tournament/Passtime/Highlander/MvM) | wysoka | dyscyplina bramy (`sixes_max_per_team > 0` w każdej ścieżce) + run regresji T8 przed commitem każdego patcha |
| R4 | brak lokalizacji PL (`mod_tf_polish.txt`) dla nowych stringów UI | niska | v1 = literały z tabeli definicji (D7); poprawka lokalizacyjna później |
| R5 | dryf stanu slotów po rozłączeniu/reconnect | średnia | audyt hooków sprzątania **przed** Patch #3 (Q1) + test T5 |
| R6 | interakcja `mp_tournament`/ready-up z bramką startu na CP LAN niepotwierdzona live (F17) | średnia | weryfikacja live przed Patch #7 (Q3) |
| R7 | ograniczenia testów jednoosobowych (stary harness botów usunięty po Patch #1) | średnia | metody testowe z Q6; nowy tool testowy tylko po zgodzie użytkownika |

---

## 9. Decyzje projektowe

| # | Decyzja | Uzasadnienie |
|---|---|---|
| D1 (rewizja §13) | Bramą systemu ról/lobby jest **nowy osobny CVar `sixes_enabled`** (domyślnie 0, replikowany); `sixes_max_per_team > 0` zachowuje dotychczasowe znaczenie Patch #1 (wyłącznie limit graczy). Limit i aktywacja ról są niezależne. | decyzja użytkownika + audyt §13.3; Patch #1 nietknięty |
| D2 | Serwer autorytatywny co do drużyny i klasy: w fazie lobby klasyczne `jointeam`/`joinclass` są ignorowane (z logiem); Patch #1 zostaje siatką bezpieczeństwa | wymagań briefu („klient nigdy nie przypisuje sam”), zero kolizji z istniejącym kodem egzekwowania |
| D3 | Rola = 1 slot/drużynę; obsadzenie trzymane na serwerze jako tablica `[team][role] → userid`; klasa wyprowadzana z definicji roli | rozszerzalność (nowe role = nowe entry), gwarancje atomowości po stronie serwera |
| D4 | Auto-przypisanie drużyny: mniejsza liczba graczy wygrywa, remis → zmienność; brak ręcznego wyboru drużyny w v1 | prostota + determinizm; nadpisywanie hosta = Patch #6 |
| D5 | Sync stanu przez replikowany game event z pełnym stanem (O1); sendprop-y per gracz odłożone | jedna prawda o obsadzeniu, prosta obsługa disconnect-ów |
| D6 | UI: jeden nowy panel (`PANEL_SIXES_LOBBY`), rejestrowany w dwóch zweryfikowanych punktach (F2); serwer pushuje go w punktach F8 wyłącznie w trybie Sixes; menu klas omijane w fazie ról | wykorzystanie istniejących mechanizmów, brak zmian dla innych trybów |
| D7 | Lokalizacja v1: literały nazw ról w `sixes_roles.h`, bez zależności od plików resource | `mod_tf_polish.txt` nie istnieje (R4); bloki lokalizacyjne później |
| D8 | Patch #2 = wyłącznie dokument; żadnych zmian w kodzie dopóki plan Patch #3 nie zostanie zatwierdzony przez użytkownika | wymóg usera („analiza zanim implementacja”) |

---

## 9.1 Patch #15 — samonaprawa klasy przy ponownym wyborze roli

Bramka startu z Patch #14 sprawdza zgodność klasy docelowej z rolą. Audyt wykazał,
że ścieżka ponownego kliknięcia już posiadanej roli zwracała sukces bez ponownej
synchronizacji klasy. Jeśli inna ścieżka serwerowa zmieniła `GetDesiredPlayerClassIndex()`,
gracz mógł utknąć z poprawnym slotem i niepoprawną klasą.

Patch #15 zmienia ten przypadek w bezpieczną operację naprawczą:
- prawidłowa klasa nadal oznacza idempotentny no-op;
- niezgodna klasa jest przywracana do klasy wymaganej przez rolę;
- emitowany jest standardowy event `player_changeclass`;
- włączony ready-up jest resetowany, a gracz nieżyjący otrzymuje respawn;
- naprawa jest blokowana w ostatnich pięciu sekundach odliczania.

Weryfikacja statyczna nie zastępuje kompilacji ani testu live. Należy sprawdzić
ponowne kliknięcie tej samej roli po wymuszonej zmianie klasy oraz potwierdzić,
że odliczanie ready-up zostaje zresetowane.

## 9.2 Patch #16 — egzekwowanie klasy w serwerowym handlerze

Audyt wykazał, że sama walidacja komendy klienta `joinclass` nie pokrywa
wszystkich wywołań: inne systemy serwera mogą wywołać
`CTFPlayer::HandleCommand_JoinClass()` bez przechodzenia przez dispatcher
komend klienta.

Patch #16 dodaje kontrolę bezpośrednio w tym wspólnym handlerze, po rozwiązaniu
klasy (również dla `random` i `auto`), a przed dalszymi skutkami zmiany:
- gracz Sixes musi posiadać aktywny slot roli;
- żądana klasa musi odpowiadać klasie tej roli;
- wywołanie bez slotu lub z inną klasą jest odrzucane.

To uzupełnia, a nie zastępuje, kontrolę komendy klienta i bramkę startu meczu.
Ponieważ ograniczenie pojedynków może nadpisać klasę już po początkowej walidacji,
Patch #16 ponownie sprawdza klasę końcową bezpośrednio przed jej zapisaniem.
Nadal potrzebny jest audyt innych bezpośrednich wywołań
`SetDesiredPlayerClassIndex()` oraz kompilacja i testy live.

## 9.3 Patch #17 — walidacja składu przy ready-up między rundami

Audyt `BetweenRounds_Think()` wykazał, że standardowy ready-up uruchamiał
odliczanie bez ponownego sprawdzenia sześciu slotów ról. Sam limit sześciu
graczy i liczba gotowych osób nie gwarantują kompletnego składu po disconnect
lub zmianie drużyny.

Patch #17 dodaje wspólny walidator pełnego składu:
- obie drużyny muszą mieć dokładnie sześciu graczy;
- wszystkie sześć slotów musi wskazywać różne, podłączone osoby z właściwej drużyny;
- każda osoba musi mieć klasę wymaganą przez przypisaną rolę.

W trybie Sixes gracz nie może ustawić ready przy niekompletnym składzie.
Jeżeli skład stanie się nieprawidłowy w trakcie odliczania między rundami,
odliczanie i stare flagi ready są resetowane. Po uzupełnieniu roli obie drużyny
muszą ponownie przejść ready-up.

To jest kontrola serwerowa; wymaga kompilacji oraz testu disconnect/reconnect
i zmiany roli między rundami.

## 9.4 Patch #18 — blokada zmiany drużyny w trakcie rundy

Role są przypisane do konkretnej drużyny. Zwykła komenda `jointeam` pozwalała
jednak graczowi próbować opuścić skład w trakcie aktywnej rundy, a automatyczne
balansowanie mogło przenosić graczy niezależnie od ich ról.

Patch #18:
- odrzuca każdą zmianę drużyny podczas aktywnej rundy, również próbę dołączenia
  z spectatora/unassigned do składu po disconnect;
- nadal dopuszcza zmianę drużyny w PREGAME i BETWEEN_RNDS, gdzie gracz musi
  ponownie wybrać rolę;
- wyłącza automatyczne balansowanie drużyn w Sixes, ponieważ sloty ról są
  przypisane do konkretnej strony.

Wymagany test: próba `jointeam` i `spectate` w trakcie rundy, a następnie
zmiana drużyny w przerwie i ponowne kompletowanie ról.

## 9.5 Patch #21 — fail-closed bez turniejowego ready-up

Audyt wykazał, że bramka pierwszego startu była aktywna tylko wtedy, gdy
`UsePlayerReadyStatusMode()` zwracało true. Wyłączenie `mp_tournament_readymode`
mogło więc ominąć bramkę Sixes i przywrócić vanilla start po dołączeniu pierwszego
gracza. Dodatkowo ścieżka GC-managed match zwracała wynik przed kontrolą ról.

Patch #21:
- odmawia startu Sixes w PREGAME, gdy tournament ready mode jest wyłączony;
- loguje przyczynę tylko raz, aż ready mode zostanie przywrócony;
- nie pozwala GC-managed match shortcut ominąć bramki, gdy `sixes_enabled` jest
  aktywne;
- kompiluje walidację slotów i bramkę startu wyłącznie w `GAME_DLL`, ponieważ
  tablica slotów jest stanem serwerowym, niedostępnym w client DLL.

Konfiguracja Sixes już włącza `mp_tournament 1` i `mp_tournament_readymode 1`.
To zabezpieczenie chroni przed przypadkową zmianą tych ustawień w trakcie
uruchamiania serwera. Wymaga builda i testu z readymode=0 oraz trybem GC.

## 9.6 Patch #22 — blokada wymuszonych zmian drużyny poza lobby

Patch #18 zabezpieczał komendę klienta `jointeam`, ale audyt wykazał, że
`CTFPlayer::ForceChangeTeam()` jest osobną ścieżką używaną przez serwerowe
i administracyjne przeniesienia. Omija ona `HandleCommand_JoinTeam()`.

Patch #22:
- blokuje każdą rzeczywistą zmianę drużyny przez `ForceChangeTeam()`, gdy
  `sixes_enabled` jest aktywne;
- wymusza użycie lobby ról jako jedynej ścieżki zmiany strony i rezerwacji slotu;
- pozostawia kontrolowaną ścieżkę `SixesTrySelectRole() → ChangeTeam()`
  nietkniętą.

Wymagany test: administracyjne/wymuszone przeniesienie gracza w PREGAME,
BETWEEN_RNDS i podczas rundy; zwykły wybór roli nadal powinien pozwalać na
zmianę strony, jeśli wybrana rola jest wolna.

## 9.7 Patch #23 — wyłącznie ludzki skład 6v6

Sixes jest trybem competitive dla dwunastu graczy. Bez dodatkowej kontroli bot
mógłby zostać przydzielony do slotu przez ścieżkę serwerową, a sama walidacja
sprawdzała tylko userid, drużynę i klasę.

Patch #23:
- odrzuca próbę wyboru roli przez bota;
- odrzuca boty podczas walidacji pełnego składu między rundami;
- odrzuca boty również w bramce pierwszego startu.

W ten sposób bot nie może zastąpić człowieka i sprawić, że skład 6v6 zostanie
uznany za kompletny. Wymagany test: dodanie bota do drużyny i próba uruchomienia
meczu z jednym botem zamiast człowieka.

## 10. Otwarte pytania (do domknięcia przed odpowiednim patchem)

| # | Pytanie | kiedy potrzebne |
|---|---|---|
| Q1 | Dokładne hooki sprzątania disconnect/reconnect dla zwalniania slotu (ścieżki teardown `CTFPlayer`/`TFGameRules`) — audyt kodu | przed Patch #3 (S4) |
| Q2 | Wykrywanie hosta listen-servera jest rozwiązane: `UTIL_GetListenServerHost()` zwraca hosta; istniejący kod `tf_player.cpp` już porównuje `this` z tym wskaźnikiem. Jeśli dodamy komendę host-start, autoryzować ją przez ten helper, nie przez `entindex()==1` ani `!IsDedicatedServer()`. | `tf_player.cpp` — istniejące użycie `UTIL_GetListenServerHost()` |
| Q3 | Ready-up między rundami używa wbudowanego `mp_tournament_readymode`. Pierwszy start ma osobną bramkę Sixes: `BHavePlayers()` czeka na komplet 12 slotów ról, zgodność klasy gracza z rolą, gotowość obu drużyn i countdown; komenda oraz HUD ready obsługują `GR_STATE_PREGAME`. Nadal wymagane: build/live test CP i decyzja, czy host potrzebuje osobnego ręcznego override (automatyczny start po ready już działa). | przed testem lokalnym 6v6 |
| Q4 | Polityka na zjedzie w trakcie meczu: 5v6 dalej / pauza / restart — decyzja produktowa + implementacja | przed Patch #7 |
| Q5 | Dokładny payload eventu lobby (pola typowane vs pakowany string) — decyzyjne przy implementacji | Patch #3/#4 |
| Q6 | Feasibility i metoda dwóch egzemplarzy gry na jednej maszynie do testów 2-graczowych (dwa profile/userdata? osobna kopia `game/`?) | przed testami Patch #3+ |

---

## 11. Proponowany zakres Patch #3 — server-only, bez VGUI (do zatwierdzenia)

Pliki i zmiany:

1. **Nowy:** `src/game/shared/tf/sixes_roles.h` (+ ew. `.cpp`) — tablica definicji ról (§3),
   statyczne API (`SixesRoles_ValidateConsistency`, lookup po id, klasa z roli).
2. **`tf_gamerules.cpp/.h`:** stan obsadzenia + init/reset (po audycie Q1) + wywołanie walidatora
   przy ładowaniu reguł (błąd w logu → wyłączenie trybu Sixes, nie crash — fail-safe).
3. **`tf_player.cpp`:** handler `sixes_select_role <id>` w `OnClientCommand` (walidacja, przyznanie
   slotu, team wg D4, `ChangeTeam`, `SetDesiredPlayerClassIndex`, log); bramkowanie klasycznych
   komend w fazie lobby (D2/S1-S3) — minimalnie: ignored + log.

Opcjonalnie (wymaga zgody): tymczasowa komenda serwerowa `sixes_status` do weryfikacji z konsoli.

**Kryteria akceptacji Patch #3:**
- log pokazuje: walidator przechodzi, przyznanie drużyny „mniejsza liczba” działa, klasa ustawiona
  zgodnie z rolą, rozłączenie zwalnia slot (T5-środek), duplikat roli odrzucony;
- brak `sixes_6v6.cfg` = zero zmian zachowania (T8-lite);
- build Release przechodzi, sanity-run z Patch #1 bez regressji.

**Weryfikacja na żywo:** wymaga metody z Q6 — jeśli dwa egzemplarze nie wyjdą, proponuję przed
Patch #3 dodać minimalny, kontrolowany test-command (tylko do zbudowania harnessa), po Twojej zgodzie.

---

## 12. Dalsze kroki

1. User zatwierdza dokument + zakres Patch #3 (§11).
2. Audyt Q1 (hooki disconnect) — krótkie dopisanie do tego dokumentu, potem kod.
3. Implementacja server-only → raport z logów i wyników T-scenarios → commit dopiero po Twoim „OK”.

---

## 13. Uzupełnienie audytu Q1 i decyzja o bramie (dodane przed Patch #3)

### 13.1 Audyt Q1 — hooki disconnect/reconnect i zwalnianie slotu

| # | Fakt | Gdzie |
|---|---|---|
| Q1-F1 | Główny hook rozłączenia gracza w TF to `CTFPlayer::TeamFortress_ClientDisconnected()` — wołane per gracz z `CTFGameRules::ClientDisconnected( edict_t * )`. To tu zwalniamy slot. | `tf_player.cpp:13391-13447`; wywołanie: `tf_gamerules.cpp:13290` (definicja), `:13387` (wołanie) |
| Q1-F2 | **Krawędź:** komentarz w `tf_gc_server.cpp:1419-1420` mówi, że kod disconnect-ów NIE jest wołany z gamerules/player gdy stan == `GR_STATE_GAME_OVER` (patrz `CServerGameClients::ClientDisconnect`). Zależne od tego są ścieżki czyszczenia (np. kolejka arena). | `tf_gc_server.cpp:1408-1420` |
| Q1-F3 | Nowe połączenie otrzymuje nowy serwerowy `userid`, nawet jeśli silnik ponownie wykorzysta ten sam `entindex`. Dlatego tablica slotów przechowuje `userid`, a getter rozwiązuje go do aktualnego gracza i sprawdza `IsConnected()` oraz drużynę. Dzięki temu pominięty hook disconnect nie może przekazać roli następnej osobie zajmującej ten sam slot encji. | `SixesGetRoleSlotOccupant` w `tf_gamerules.cpp` |
| Q1-F4 | Druga droga zwalniania slotu: gdy gracz dobrowolnie opuszcza drużynę grywalną (`TEAM_SPECTATOR`/`UNASSIGNED`) — hook na końcu `CTFPlayer::ChangeTeam`, po `BaseClass::ChangeTeam(...)` (liczba graczy w drużynie jest już zaktualizowana — dowód: identyczny wzorzec odczytu `GetTeamNumber()` tuż po `ChangeTeam` w `tf_player.cpp:7420-7421`). `ChangeTeam` ma wiele wczesnych powrotów (zła drużyna, duch, coaching, ta sama drużyna) — na tych ścieżkach numer drużyny się nie zmienia, więc brak zwolnienia jest poprawny. | `tf_player.cpp:6635-6763` |

**Wniosek dla Patch #3:** slot zwalniamy w trzech punktach: (1) `TeamFortress_ClientDisconnected`,
(2) dobrowolna zmiana drużyny poza RED/BLU w `ChangeTeam`, (3) samoleczenie — każda odczytana pozycja
slotu przechodzi walidację `userid → połączony gracz → drużyna`, więc wpisy po krawędzi Q1-F2 wygasają bez ryzyka przejęcia slotu przez ponownie użyty `entindex`.
Osobny „sweep co tik” jest zbędny (koszt/bezpieczeństwo).

### 13.2 Audyt ścieżek `jointeam`/`joinclass` — gdzie legalna jest blokada

| Ścieżka | Wywołanie | Czy dotknięta blokadą Patch #3? |
|---|---|---|
| Komendy użytkownika z klienta | dyspozytor `CTFPlayer::OnClientCommand`: `jointeam` (`tf_player.cpp:7386-7399`), `joinclass` (`:7450-7466`), `jointeam_nomenus` (`:7400-7411`, tylko X360) | **TAK — jedyny legalny punkt blokady.** Gate w gałęziach dyspozytora; `HandleCommand_JoinTeam/JoinClass` nietknięte. |
| Boty | `tf_bot_temp.cpp:539/542/810/816/1471/1526`, populator `:1118` | NIE — wołają `HandleCommand_*` bezpośrednio, omijają `OnClientCommand`. |
| Wewnętrzne serwera | `show_motd → HandleCommand_JoinTeam("spectate")` (`:8032`), arena `"random"` przy respawnie (`:14644`) | NIE — jak wyżej; blokada na warstwie user-command ich nie dotyka. |
| HL2MP/MvM/other mods | `hl2mp_player.cpp`, bot proxy/generator | NIE — inne moduły, inny dyspozytor. |

Wniosek: blokada wyłącznie w `OnClientCommand` (warstwa komend użytkownika), warunkiem `sixes_enabled && gracz nie posiada slotu`; komunikat + wpis w logu. Operacje serwerowe, boty i inne tryby nietknięte — zgodnie z uwagą #2 użytkownika. Gałąź `jointeam_nomenus` (X360-only) celowo bez zmian (nieosiągalna na LAN PC; odnotować jako znaną lukę do Patch #4/5, jeśli kiedykolwiek relevantna).

Punkty auto-open (`team_ui_setup`, `show_motd`, `closedwelcomemenu`) pozostają nietknięte w Patch #3 — celowo: brak UI (uwaga #5), a cfg-ów Sixes **nie** ustawiają `sixes_enabled 1` do czasu patcha #4/#5, żeby tryb Sixes pozostał grywalny na tym etapie. Włączenie testujemy ręcznie z konsoli w trakcie weryfikacji.

### 13.3 Decyzja: brama Sixes — osobny `sixes_enabled`

Decyzja (realizuje prośbę użytkownika, uwaga #1): **tak, osobny CVar.**

- `sixes_max_per_team` (>0) = egzekwowanie limitu graczy na drużynę — znaczenie z Patch #1 bez zmian, kod capu nietknięty.
- `sixes_enabled` (nowy, domyślnie `"0"`, `FCVAR_REPLICATED|FCVAR_NOTIFY`) = przełącznik całego systemu ról/lobby (Patch #3+: obsadzenie slotów, blokada klasycznych komend w fazie bezslotowej, później lobby/eventy).
- Uzasadnienie: limit graczy jest niezależny od aktywacji systemu ról (można wymusić „6 na drużynę” bez systemu ról i odwrotnie); zerowe ryzyko regresji Patch #1 dla istniejących konfiguracji; łatwy rollback przez jeden cvar.
- Konsekwencje dla cfg: `sixes_*.cfg` NIE ustawiają `sixes_enabled 1` w Patch #3 (bez UI nieaktywny system paraliżowałby tryb); aktywacja w cfg przyjdzie razem z panelem w patchu #4/#5.


Role naming update: the second Scout slot is displayed as **Pocket Scout** and uses `pocket_scout`. The former `combo_scout` command ID remains accepted as a compatibility alias.
