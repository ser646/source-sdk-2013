# Instrukcja: sterowanie komputerem + uruchamianie gry Sixes

Ten plik jest dla agentów OpenCode (i usera) — opisuje jak obsługiwać pulpit przez
MCP `computer-use` oraz jak budować i uruchamiać moda **Sixes** (6v6 TF2 na Source SDK 2013).
Krótsza wersja z najważniejszymi zasadami jest w `AGENTS.md`, który wczytuje się automatycznie
w każdej nowej sesji.

---

## 1. Sterowanie komputerem — MCP `computer-use`

Serwer jest podłączony do OpenCode (user włączył go w Unsloth Desktop). Ma **36 narzędzi**,
ale NIE są wywoływalne bezpośrednio — tylko przez Code Mode, czyli narzędzie `execute`:

```js
await tools["computer-use"].computer_list_windows({ limit: 50 })
await tools["computer-use"].computer_mouse_click({ x: 1656, y: 1027 })
await tools["computer-use"].computer_key({ key: "ESC" })
```

Ważne narzędzia (nazwy pełne, prefiks `tools["computer-use"].`):

| Narzędzie | Po co |
|---|---|
| `computer_screenshot` | Zrzut ekranu — **główny kanał percepcji**; klawisz `read` na pliku zwraca obraz, który widzę. Parametry: `monitor` (0=cały pulpit), `region`, `scale`. |
| `computer_list_windows` | Lista okien: `title`, `process`, `pid`, `rect` (x,y,w,h), `is_active`. Szukam po `process: mod_tf_win64.exe` lub tytule „Frog Fortress 2". **hwnd zmienia się przy każdym uruchomieniu gry.** |
| `computer_mouse_click/move/drag/scroll/double_click` | Klik/kursor/przeciągnięcie w pikselach wirtualnego pulpitu. |
| `computer_key`, `computer_hotkey`, `computer_type` | Klawisz specjalny (ESC, ENTER, F1–F12...), akord (`["CTRL","C"]`), wpisywanie tekstu (obsługa Unicode; długi tekst → clipboard+Ctrl+V). |
| `computer_focus_window` | Próba aktywacji okna po hwnd/tytule — **patrz sekcja o focus lock poniżej.** |
| `computer_restore_window` / `computer_maximize_window` / `computer_minimize_window` | Zarządzanie oknem. ⚠️ Maximize w TF2 psuje layouty — patrz pułapki. |
| `computer_get_active_window`, `computer_mouse_position`, `computer_list_monitors` | Odczyt stanu (bez ruchu). Bezpieczne, gdy user jest przy komputerze. |
| `computer_wait`, `computer_wait_for_window` | Czekanie (max 60 s na call; poll listy okien). |
| `computer_click_text`, `computer_find_text`, `computer_ocr`, `computer_wait_for_text` | **OCR NIE jest zainstalowany** w tym MCP — zwracają błąd `OCR not installed. Run: pip install opencode-computer-use[ocr]`. Nie ma potrzeby naprawiania: lokalizuję UI wizualnie ze zrzutów (`read`). Jeśli user kiedyś zainstaluje extra, te narzędzia zaczną działać. |
| `computer_find_element`, `computer_ui_tree`, `computer_invoke_element`, `computer_element_exists` | UI Automation — **TF2 (Source Engine) nie wystawia drzewa UIA**, nie trać na to czasu. Działa dla zwykłych aplikacji Windows. |
| `computer_emergency_stop` | Kill-switch myszki/klawiatury (`reset: true` przywraca). Użyj tylko gdy coś poszło fatalnie. |
| `computer_overlay_show` / `computer_overlay_hide` | Banner „OpenCode using your computer – do not touch mouse/keyboard". User jest na współdzielonej maszynie — po długich operacjach upomnij usera, żeby nie ruszał myszką/klawiaturą. |

### Współrzędne i skalowanie

- Współrzędne kliknięć = **piksele wirtualnego pulpitu**. Monitor 0 to 1920×1080 @ 100%
  (scale 1.0), więc `computer_screenshot` mapuje się **1:1** na współrzędne kliknięcia.
- Zrzuty GDI robione ręcznie w PowerShellu wymagają `SetProcessDPIAware` dla pikseli
  fizycznych (przy 100% skalacji wychodzi to samo, ale przy innej rozdzielczości/DPI — nie).

### 🔒 Pułapka focus lock (ważne!)

Windows blokuje przejmowanie foregroundu, dopóki OpenCode trzyma fokusem:
`computer_focus_window` zwraca `"focused": false`, a `SetForegroundWindow` wprost zawodzi.
Sprawdzony obejście — **Alt-tap + AttachThreadInput** (PowerShell):

```powershell
Add-Type @"
using System; using System.Runtime.InteropServices;
public class G {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
  [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool f);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte s, uint f, UIntPtr e);
}
"@
$p = Get-Process -Name mod_tf_win64   # lub docelowy proces
[G]::keybd_event(0x12,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60; [G]::keybd_event(0x12,0,2,[UIntPtr]::Zero)  # Alt tap
for ($i=1; $i -le 6; $i++) {
    $mine = [G]::GetCurrentThreadId()
    $fg   = [G]::GetForegroundWindow(); $th = 0
    [G]::GetWindowThreadProcessId($fg, [ref]$th) | Out-Null
    [G]::AttachThreadInput($mine, [uint32]$th, $true)
    [G]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
    [G]::AttachThreadInput($mine, [uint32]$th, $false)
    Start-Sleep -Milliseconds 500
}
```

Alternatywnie: poproś usera, sam kliknie w okno gry / Alt+Tab — najszybsza droga.

### ⚠️ Pułapki zaobserwowane na żywo (2026-12-10)

1. **Nie wymuszaj fullscreen/maximize na TF2** (`computer_maximize_window`). Po zmaksymalizowaniu
   okna grafika się rozciągnęła, a hitboxy przycisków nie pokrywały się z rysunkiem — klik w
   „widoczny" przycisk trafiał obok. Zasada: **trzymaj okno gry w normalnym rozmiarze**; jeśli
   layout kiedyś się rozjedzie → `computer_restore_window` albo poproś usera o ręczne przywrócenie.
2. **Nigdy nie zakładaj, że klik zadziałał** z powodu „Click done" / „cursor moved". Po każdej
   akcji: świeży `computer_screenshot` (lub zrzut GDI) i **wizualna weryfikacja zmiany na ekranie**.
   Jeśli brak reakcji → przeprecyzuj pozycję ze świeżego zrzutu i kliknij ponownie raz.
3. Intro „Witamy! Wesołych Świąt!" + przycisk **KONTYNUUJ** to stockowe behaviour TF2 w grudniu —
   nie bug moda; przycisk jest przyklejony do dolnego prawego narożnika okna gry.
4. Skrypty pomocnicze leżą w `%TEMP%\opencode\` (`sixes_shot.ps1`, `sixes_focus_capture.ps1`) —
   **Temp czyści się po restarcie**; jeśli brak, odtwórz je z tego dokumentu (snippet focusu
   powyżej + zwykły GDI capture: `CopyFromScreen` na bitmapę zapisywaną do PNG).

### Bezpieczeństwo współdzielenia maszyny

User pracuje na tym samym komputerze przez OpenCode. Przed przejęciem inputu:
(upomnij o bannerze, sprawdź `computer_get_active_window`), po zakończeniu wróć focus do
OpenCode (`computer_focus_window { target: "OpenCode" }`) albo poproś usera o Alt+Tab.

---

## 2. Budowanie i uruchamianie gry Sixes

Ścieżki (repo = `C:\Users\ser646\Desktop\Projekty\Sixes\source-sdk-2013`):

- Skrypt Release buildu: **`C:\Users\ser646\Desktop\Projekty\Sixes\tools\build.ps1`**
  (jest w katalogu nadrzędnym repo, nie w repo).
- Binarka gry: `game\mod_tf_win64.exe`, working directory = katalog `game`.

### Budowanie

```powershell
Stop-Process -Name mod_tf_win64 -Force -ErrorAction SilentlyContinue   # ZAWSZE najpierw!
# exe zablokowany → MSB3073 przy kopiowaniu; też dublujące się instancje
& C:\Users\ser646\Desktop\Projekty\Sixes\tools\build.ps1
```

### Uruchamianie gry (LAN 6v6, test mapy cp_granary)

```powershell
$game = "C:\Users\ser646\Desktop\Projekty\Sixes\source-sdk-2013\game"
$p = Start-Process -FilePath "$game\mod_tf_win64.exe" `
    -ArgumentList @('-allowdebug','-condebug','+exec','sixes_6v6.cfg','+map','cp_granary') `
    -WorkingDirectory $game -PassThru
Write-Host ("PID=" + $p.Id)
```

- `-condebug` — **dodawaj zawsze**, inaczej `game\mod_tf\console.log` zostaje stary (pułapka,
  już mnie zabaczyła: wyglądało jak zamrożony serwer, a log był po prostu nieaktualny).
- Zwykła gra bez Sixes: tylko `-allowdebug -condebug +map cp_granary`.
- Konfiguracja Sixes leży w `game\mod_tf\cfg\`: `sixes_6v6.cfg` (reguły 6v6),
  `sixes_base.cfg`, `sixes_whitelist.txt`.
- Zaczekaj ~30–60 s na wczytanie mapy; potem okno „Frog Fortress 2 - Direct3D 9 - 64 Bit"
  można znaleźć przez `computer_list_windows`.

### Trwale zapisane ustawienia klienta (już są, nie ruszaj)

- `game/mod_tf/cfg/config.cfg`: `con_enable "1"` (konsola; klawisz `~`/`` ` `` = toggleconsole)
  oraz `m_rawinput "0"`.
- Konsola w grze: Settings → Keyboard → Advanced → „Włącz konsolę" (user już włączył).

### Weryfikacja serwera (nie ufaj sam zrzutom)

- Logi: `game\mod_tf\console.log` (przy `-condebug`).
- Reguły Lineup egzekwowane serwerowo: klasa 2×Scout/2×Soldier/1×Demoman/1×Medic (`tf_player.cpp`),
  cap zespołu `sixes_max_per_team` = 6; mirror limitów drużyn client-side: `tf_teammenu.cpp`.
  Wymagane bronie = domyślny ekwipunek klas (whitelist blokuje wszystko poza lineup).
- Diagnostic dump (`sixes_dump.txt`, `sixes_diag_*`) i harness bot-test (`sixes_spawn_bots`)
  zostały **usunięte ze źródła** po weryfikacji GUI — nie ma ich w repo; w razie potrzeby przepisz.

---

## 3. Zasady pracy usera (trzymać sztywno)

1. **Test najpierw, commit dopiero po zweryfikowaniu** na żywo.
2. NIGDY nie commitować: `game/mod_tf/maps/cp_granary.bsp` oraz `opencode.json`.
3. Gałąź pracy: **`sixes/dev`**. Przed commitem zrób `git status` i sprawdź, co dokładnie wchodzi.

---

## 4. Szybka checklista „nowy chat → steruję TF2"

1. Zbuduj (jeśli kod się zmieniał) lub uruchom grę komendą z §2.
2. `computer_list_windows` → znajdź okno gry po `mod_tf_win64.exe`.
3. Przejmij focus (§1, snippet Alt-tap albo poproś usera o Alt+Tab).
4. `read` na zrzucie ekranu (`computer_screenshot`) → ustal pozycje UI **wizualnie**.
5. `computer_mouse_click` we wskazane współrzędne → **nowy zrzut i potwierdzenie efektu**.
6. Logi serwera: `console.log`.