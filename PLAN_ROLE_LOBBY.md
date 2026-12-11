# Sixes — Role Lobby & Matchmaking (plan graficznej przebudowy wyboru drużyny/klasy)

Status: **PROPOZYCJA — czeka na akceptację kierunku** (uwaga: pliki nie commitowane bez „tak" usera).
Data: 2026-12-10, po Patch #1 (`1df1c2b1` — lineup egzekwowany serwerowo + mirror client-side).

---

## 1. Cel i wizja docelowa

**Dziś (Patch #1):** gracz łączy się → ekran drzwi drużyn → limitowane paski klas (serwer egzekwuje,
klasy poza lineup zablokowane) → spawn z domyślnym ekwipunkiem.

**Docelowo:** gracz w jednym menu wybiera **rolę**, którą chce grać — np. *Flank Scout*, *Pocket Scout*,
*Demoman* — i EITHER od razu dobiera się do wolnego slotu, ORAZ trafia do **kolejki („szukam gry")**,
z której matchmaking/dopasowanie obsadzi go w pełnym składzie 6v6 po obu stronach.

Kluczowe zmianyUX:
1. **Brak ekranu drzwi drużyn** (w LAN host: menu role robi wszystko automatycznie).
2. **Wybór postaci = wybór roli w obrębie dozwolonych klas lineup** (4 karty: Scout, Soldier, Demoman, Medic),
   z podrolami i live statusem obsadzenia slotów po obu drużynach.
3. Respawnowe menu klas później odziedziczy ten sam język ról (spójny UX w trakcie gry).

---

## 2. Stan obecny — realne punkty integracji (zweryfikowane w tym buildzie)

| Co jest dziś | Gdzie (pliki/build) | Rola w nowym planie |
|---|---|---|
| Ekran „drzwi" drużyn = `PANEL_TEAM` (`CTFTeamMenu`) | `src/game/client/tf/vgui/tf_teammenu.cpp` (+ nasz client-mirror capu, linie ~811/826) | **Wyłączyć w trybie Sixes** na rzecz panelu Role Lobby; mirror capu zostaje jako zapas dla ścieżki awaryjnej |
| Route'owanie i rejestr paneli viewport | `src/game/client/tf/vgui/tf_viewport.cpp` (`AddNewPanel`, `CreatePanelByName`, auto-show) | **Tu rejestrujemy nowy `PANEL_SIXES_LOBBY`** i przekierowujemy auto-open |
| Auto-open menu po intro/briefingu | `src/game/client/tf/vgui/tf_intromenu.cpp` (ShowPanel CLASS_RED/BLUE po przejściu) | Punkt przechwycenia: zamiast otwierać TEAM/CLASS → otwórz lobby |
| Respawnowe menu klas | `src/game/client/tf/vgui/tf_classmenu.cpp` (`PANEL_CLASS_RED/BLUE`) | Etap #2B: przebudowa na karty ról (offclass nadal zablokowany — dowód GUI już mamy) |
| Egzekwowanie capu + limitów klas | `tf_player.cpp` (`SixesResolveJoinTeam`, blokada `jointeam`), `tf_gamerules.{cpp,h}` (`sixes_max_per_team`) | **Nienaruszone** — role lobby tylko je „karmi" poprawnymi decisionami; całość przechodzi te same checki |
| Configi reguł | `cfg/sixes_6v6.cfg`, `sixes_base.cfg`, `sixes_whitelist.txt` (już w repo) | Źródło prawdy dla limitów; roledefs dodamy jako nową tabelę/shared header |

Wniosek: **silnik egzekwowania zostaje**; przebudowa dotyczy warstwy UI + dodania managera slotów/ról
po stronie serwera. Ryzyko regresji Patch #1 jest małe, bo dotknięte pliki są dobrze znane.

---

## 3. Proponowana architektura

```
┌──────────── CLIENT (VGUI) ────────────┐      ┌──────────── SERVER ─────────────┐
│ PANEL_SIXES_LOBBY (nowy)              │      │ CSixesRoleManager (nowy,         │
│  - karty klas + chipy ról             │ cmd/ │   w tf_gamerules.cpp)            │
│  - live sloty: FREE/TAK per team+role │──────▶  - walidacja (class,role) vs stan │
│  - przyciski: „Dołącz i graj",         │      │  - auto-przydział drużyny+klasy │
│    „Szukam gry" (kolejka), status     │◀──────│    (reuse SixesResolveJoinTeam) │
│  - sync obsadzenia: eventy/replicated │ events│  - kolejka ról + dopasowanie     │
└───────────────────────────────────────┘      └─────────────────────────────────┘
        respawn: tf_classmenu (etap #2B, spójne role chips)
```

**Przepływ LAN (host = listen server, serwer i klient w jednym procesie):**
1. Połączenie → config Sixes exec → zamiast drzwi otwiera się `PANEL_SIXES_LOBBY`.
2. Gracz klika kartę klasy + chip roli (np. Scout → *Flank*) → „Dołącz i graj".
3. Klik wysyła żądanie do serwera (**MVP: ścieżka lokalna** — wzorce już sprawdzone: `+exec`-owe
   callbacki cvar i wywołania w processie hosta działają; dla dedykowanego serwerowego etap #3
   trzeba zweryfikować rejestrację usermessage/game-event client→server w shared code — SPIKE).
4. `CSixesRoleManager`: sprawdza wolny slot RED/BLU → przydział przez istniejącą egzekucję
   (`SixesResolveJoinTeam` + auto-class) → jeśli brak miejsca: stan „W kolejce" i callback przy zwolnieniu.
5. Spawn → normalna gra; respawn menu pokazuje potem role chips (etap #2B).

**Sync stanu obsadzenia (live w panelu):** serwer rozgłasza snapshot slotów prostym mechanizmem
(game event + mirror cvars „read-only" — wzorzec z Patch #1 udowodniony); panel odświeża karty
i wygasza occupied chipy. Kolizje („ktoś wziął slot w tej samej chwili") → server refuses, klient
dostaje powód w HUD/panelu (ten sam styl co „pełne" z Patch #1).

---

## 4. Model danych

**Tabela ról (shared header `src/game/shared/tf/sixes_roles.h`, nowa):**
```
Klasa        Role (kolejność w UI)              Slotów na zespół
Scout        FLANK, POCKET                      1 + 1  (= 2 skautów lineup)
Soldier      ROCKET, SPREAD   (do potwierdzenia) 1 + 1  (= 2 soldierów)
Demoman      DEMO                            1         (= 1 demo)
Medic        MAIN                             1         (= 1 medic; off-medic później)
```
- Each `(team, class, role)` = slot z identyfikatorem; stan: `EMPTY / TAKEN(userid)`.
- Suma rolów na zespół musi równać się limitom klas (`tf_tournament_classlimit_*`) — walidacja przy starcie.
- Role defs jako dane (tablica + zlokalizowane nazwy PL/EN), nie hardcode w UI — łatwa edycja bez rekompilacji UI przy zmianach meta.

**Kolejka (docelowo #3, w MVP tylko stan per gracz):** `{userid, wanted(class,role), ts}`;
matcher: FIFO per slot, fills BOTH teams' identical composition; tie-break balance/alternacja.

---

## 5. Etapy prac (kolejność i weryfikacja — zgodnie z zasadą „test najpierw")

### Patch #2A — Role Lobby MVP (LAN host) — rozmiar M
- [ ] SPIKE VGUI: rejestracja `PANEL_SIXES_LOBBY` w `tf_viewport.cpp` + przechwytywanie auto-open
      (`tf_intromenu` chain); wypisać dokładne linie integracyjne po odczytaniu registry.
- [ ] Shared header ról + manager slotów server-side (reuse capu/egzekucji).
- [ ] Panel VGUI: karty klas, chipy ról, live sloty, przyciski dołącz/szukaj, komunikaty kolizji.
- [ ] Klient→serwer żądanie roli (MVP lokalna ścieżka; udokumentować granicę dla dedykowanego).
- [ ] Wyłączenie drzwi w trybie Sixes (`mp_tournament` + `sixes_mode` flag z configu — safety:
      vanilla server nadal pokazuje normalne menu).
- Weryfikacja: LAN run — lobby otwiera się zamiast drzwi; wybór roli = poprawny team+class;
  kolizja slotu czytelnie odmawiana; `console.log` bez błędów; klasyczne `changeteam/changetest`
  nadal działają awaryjnie.

### Patch #2B — Respawnowe menu ról-aware (rozmiar S–M)
- [ ] `tf_classmenu`: karty z chipami ról zamiast/go alongside surowych klas; tooltip „pełne" per slot.
- Weryfikacja: respawn po śmierci pokazuje spójny UX; offclass dalej zablokowany (regex na logach).

### Patch #3 — Prawdziwy matchmaking (rozmiar L, osobny epic)
- [ ] Trwała kolejka ról (in-process service; opcjonalnie later external API), rozgłaszanie stanów,
      draft/pick order, MMR, party/group queue.
- [ ] Kanalizacja client→server na dedykowanym serwerze (spike usermessage/events — ZOBOWIĄZKOWY przed startem).
- [ ] Boty LAN role-aware (odtworzyć lekki harness botów jako osobną, przemyślaną funkcję — nie „temp" kod).

---

## 6. Ryzyka i otwarte pytania

1. **SPIKE VGUI to pierwszy krok** — routing auto-open paneli po dołączeniu musi byćConfirmowany
   w kodzie (nie zgadywać); budżet: mały, ale blokuje resztę etapu #2A.
2. **Client→server na dedykowanym serwerze**: LAN host jest banalnie prosty; dla dedykowanego
   trzeba zweryfikować rejestrację wiadomości w shared code (riesgo techniczne #1 dla #3, nie dla MVP).
3. **Lokalizacja PL/EN**: role names + komunikaty — Decide: hardcoded PL na MVP vs entry in
   `resource/mod_tf_polish.txt` (plik dziś MISSING w runach — patrz sanity log; dodać dopiero gdy
   lokalizacja będzie robiona porządnie).
4. **Interakcja z ready-up turnieju** (`mp_tournament`) — potwierdzić, że auto-assign po roli nie
   psuje startu meczu/round flow (test na LAN cp_granary).
5. **Offclass/zasady later** — tabela ról zaprojektowana tak, żeby dodanie offclassów było dane-new-entry.

---

## 7. Rekomendacja („co jest najlepsze")

- **Teraz: Patch #2A (Role Lobby MVP)**, zaczyna się od SPIKE VGUI (rejestracja + auto-open),
  bo to jedyny realny unknown graficzny w tym buildzie. Reszta toknown, udokumentowane wzorce.
- Role taxonomy na start: propozycja z §4 do potwierdzenia przez usera (jedna decyzja przed robotą).
- Nie ruszać egzekwowania Patch #1 — nowa warstwa tylko się do niego podpięć; wszystkie dotychczasowe
  dowody GUI/serwer nadal ważne jako safety net.
- Matchmaking (#3) odroczyć: najpierw dokańczyć pętlę „wybierz rolę → zagraj" na LAN, potem kolejka.
