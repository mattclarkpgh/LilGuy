# Building & flashing LilGuy on Windows — step by step

This guide takes you from a fresh Windows PC to a working LilGuy you can change
and re-flash. **No prior embedded/coding experience needed** — you'll install
one toolkit, plug in the board, and run a few commands. Budget ~45 minutes, most
of it downloads.

You only do **Parts 1–2 once**. After that, your day-to-day loop is just Part 6.

> **The golden rules** (they prevent 90% of problems):
> 1. Install to a **short, simple path** with no spaces — use `C:\esp`.
> 2. Always run commands from the **"ESP-IDF PowerShell"** window (Start Menu),
>    never a normal terminal.
> 3. After every flash, the screen may be blank until you **unplug and replug**
>    the board.

---

## Part 1 — Install the toolkit (ESP-IDF) — *once*

1. Go to the Espressif Windows installer page:
   **https://dl.espressif.com/dl/esp-idf**

2. Download **"ESP-IDF v5.5.3 — Offline Installer"** (about 1.6 GB).
   - ⚠️ **Use 5.5.3**, not v6.0 or newer. LilGuy's display library requires the
     5.5 series. Do **not** use the "EIM"/v6 installer.
   - The *offline* installer bundles everything and needs no internet while it
     runs. (The small "Universal Online Installer" also works — just pick
     version **5.5.3** when it asks.)

3. Run the installer. It installs everything you need — Python, the compilers,
   Git, CMake/Ninja, and ESP-IDF itself — so you don't have to install anything
   else separately. Accept the defaults **except the install location**:
   - When asked where to install, use a **short path with no spaces**, e.g.
     `C:\esp`. (Long paths or spaces cause mysterious build failures later.)

4. At the end, leave **"Run ESP-IDF PowerShell Environment"** checked (or you'll
   find **"ESP-IDF 5.5 PowerShell"** in your Start Menu). The installer creates
   Start Menu shortcuts for an **ESP-IDF Command Prompt** and an **ESP-IDF
   PowerShell** — these are special windows that set up everything so `idf.py`
   works. **Always use one of these**, not a regular PowerShell/CMD window.

✅ **Test it:** open **"ESP-IDF 5.5 PowerShell"** from the Start Menu and type:
```
idf.py --version
```
You should see something like `ESP-IDF v5.5.3`. If it says "not recognized,"
you opened a normal terminal — close it and use the ESP-IDF shortcut instead.

---

## Part 2 — Get the LilGuy code — *once*

You already have Git (the installer included it). In the **ESP-IDF PowerShell**:

```
cd C:\
git clone https://github.com/mattclarkpgh/LilGuy.git
```

That creates `C:\LilGuy` with all the code. (Keep it near the root so the path
stays short.)

*No GitHub account needed to download it.* If you later want to send your
changes back to Matt, ask him to add you as a collaborator — but you can build
and flash all day without that.

> **Alternative (no Git):** on the repo page, click the green **Code** button →
> **Download ZIP**, and extract it to `C:\LilGuy`. Cloning is better for getting
> updates later (`git pull`), but the ZIP works fine.

---

## Part 3 — Plug in the board & find its COM port

1. Connect the board to the PC with a **USB-C data cable** (some cheap cables are
   charge-only — those won't work). Use the board's USB-C port.

2. Windows 10/11 recognizes the board automatically (no driver needed). To find
   which **COM port** it got:
   - Right-click the Start button → **Device Manager**.
   - Expand **Ports (COM & LPT)**.
   - Look for something like **"USB Serial Device (COM5)"** or **"USB
     JTAG/serial debug unit (COM5)"**. Note the number — e.g. **COM5**.

   Tip: unplug the board and watch which entry disappears, plug it back and see
   which reappears — that's your board.

If nothing shows up, see **Troubleshooting** at the bottom.

---

## Part 4 — Build & flash (first time)

In the **ESP-IDF 5.5 PowerShell**, go to the project and build it. Replace
**`COM5`** with your actual port everywhere below.

```
cd C:\LilGuy
idf.py set-target esp32s3
idf.py build
idf.py -p COM5 flash monitor
```

- `set-target esp32s3` — tells it which chip (only needed the first time).
- `build` — the **first** build downloads some libraries and compiles
  everything. This takes **5–15 minutes** and looks like it's hanging at times —
  that's normal, let it finish.
- `flash monitor` — uploads the firmware and then shows the live log from the
  board.

When it's flashed you'll see a stream of log lines. **To close the log viewer,
press `Ctrl` + `]`** (Control and the right square-bracket key).

---

## Part 5 — See the face 🙂

**After flashing, the screen is often blank. Unplug the board and plug it back
in (power-cycle).** The glowing-eye face then comes up and starts blinking.

> This is a quirk of the display: the flashing tool does a "soft" reset that
> doesn't fully wake the panel. A real unplug/replug fixes it. You only need to
> do this right after flashing.

Now try it: pick it up, give it a shake, turn it over — it should react. In the
log window you can also type commands (see the cheat-sheet at the bottom).

If flashing **failed to connect**, see Troubleshooting (download-mode button
trick).

---

## Part 6 — Your day-to-day animation loop 🎨

This is the part you'll actually live in. The face animations are small files in
`C:\LilGuy\data\clips\` — one `.json` per expression (`wiggle.json`,
`dance.json`, `blink.json`, …).

### Editing a clip

1. **Open the editor:** double-click **`C:\LilGuy\tools\face_editor.html`** — it
   opens in your web browser (works offline). It has a live preview, a timeline,
   sliders for every parameter, and onion-skinning. You can also load one of your
   drawn pose sketches as a faint reference to trace.

2. **Load a clip to edit** (optional): open an existing file like
   `data\clips\wiggle.json` in Notepad, copy its contents, paste into the
   editor's JSON box, and click **Load**. Or just start fresh.

3. **Animate**, then click **Export**, then **Download .json** (or **Copy** and
   paste into a file). Save it as the clip name, e.g. `wiggle.json`.

4. **Put it in the project:** replace the file in `C:\LilGuy\data\clips\`. The
   fastest way to iterate is to **overwrite an existing clip** (e.g. keep
   improving `wiggle.json`) so you don't have to touch anything else. To add a
   *brand-new* reaction, also add an entry in `data\personality.json` pointing a
   command or event at your new clip name.

### Seeing it on the device

Re-flash (this rebuilds the on-board files with your new clip):
```
idf.py -p COM5 flash monitor
```
Power-cycle the board, then trigger the clip. For example, `wiggle` plays on
"hello buddy", so in the log window type:
```
say hello buddy
```

### The fast inner loop (behavior & feel — no re-flash)

For tuning **how he reacts** (not the clip artwork), you can change things live
in the log window without re-flashing — type these at the `lilguy>` prompt:

| type this | what it does |
|---|---|
| `say hello buddy` | trigger a command as if spoken (plays its clip) |
| `settings` | show the current sensitivity/thresholds/volume |
| `set sensitivity 0.6` | make gestures less/more touchy (higher = touchier) |
| `set volume 90` | change speaker loudness |
| `reload` | re-read the settings & personality files from the board |
| `state` | show his current mood/state |

New **clip artwork** always needs a re-flash (step above); **feel/behavior**
tweaks can be done live and then written into `data\settings.json` /
`data\personality.json` to make them permanent.

### Worked example: add a brand-new reaction end-to-end

Say you animated a new clip and want it to play on a new command. Call it
`happy_dance`.

1. **Make the clip.** In the editor, set the **name** field to `happy_dance`,
   animate, then **Export → Download `happy_dance.json`**. Put the file in
   `C:\LilGuy\data\clips\happy_dance.json`.

2. **Tell LilGuy when to play it.** Open `C:\LilGuy\data\personality.json` in
   Notepad. Inside the `"commands"` list, add a new entry (watch the commas —
   every entry except the last needs a comma after it):

   ```json
   { "say": "happy dance", "face": "happy_dance", "sound": "trill_happy", "buzz": "double", "next": "idle" }
   ```

   - `say` — the phrase that triggers it (you'll type `say happy dance`, or speak
     it if voice is enabled).
   - `face` — your clip's name (the filename **without** `.json`).
   - `sound` — a clip from `data\sounds\` (or `""` for silent).
   - `buzz` — `none` | `short` | `double` | `pulse`.
   - `next` — where he goes afterward: `idle`, `sleep`, or `listening`.

3. **Re-flash** (this rebuilds the on-board files with both your new clip and the
   updated personality):

   ```
   idf.py -p COM5 flash monitor
   ```

4. **Power-cycle**, then in the log window type:

   ```
   say happy dance
   ```

   You should see `happy_dance` play with its sound and buzz. 🎉

**Prefer a gesture instead of typing?** Point one of the `environment` entries at
your clip — e.g. change `"pickup"`'s `"face"` to `"happy_dance"` so it plays when
he's picked up. Those fire on their own, no command needed.

> ⚠️ `personality.json` must stay valid JSON. If LilGuy ignores your change,
> you probably have a stray or missing comma — paste the file into any online
> JSON validator to spot it.

---

## Troubleshooting

**`idf.py` is not recognized**
You're in a normal terminal. Close it and open **"ESP-IDF 5.5 PowerShell"** from
the Start Menu.

**No COM port appears in Device Manager**
- Make sure the cable is a **data** cable, not charge-only. Try a different cable
  and a different USB port (prefer a port directly on the PC, not a hub).
- Unplug/replug and watch Device Manager refresh.
- If it shows under "Other devices" with a warning icon, Windows Update →
  "Check for updates" usually pulls the driver; or install the CP210x / CH343
  USB-serial driver if your board uses one (most of these boards use the chip's
  built-in USB and need no driver).

**Flashing says "Failed to connect to ESP32-S3"**
- Close any open monitor window first (only one program can use the port).
- Double-check the `COM5` number matches Device Manager.
- Put the board in download mode by hand: **hold the BOOT button, briefly press
  RESET (or PWR), release BOOT**, then re-run the `idf.py -p COM5 flash` command.
  Power-cycle afterward.

**The screen stays blank**
Unplug and replug the board after flashing (see Part 5). If it's still blank on
a normal power-on (not just after flashing), tell Matt — that's a different
issue.

**Build error mentioning the IDF version or the BSP**
You're probably on the wrong ESP-IDF version. This project needs **5.5.x**. If
you installed 6.x, re-install the **v5.5.3** offline installer.

**Weird build failures / "path too long"**
Your install path or project path has spaces or is too deep. Re-install ESP-IDF
to `C:\esp` and keep the project at `C:\LilGuy`.

**Starting a fresh session later**
You don't rebuild the world each time. Just:
1. Open **ESP-IDF 5.5 PowerShell**.
2. `cd C:\LilGuy`
3. `idf.py -p COM5 flash monitor`

---

## One-glance cheat-sheet

```
# every session
Open "ESP-IDF 5.5 PowerShell"  (Start Menu)
cd C:\LilGuy
idf.py -p COM5 flash monitor     # build + upload + view log   (use your COM port)
#   ... unplug/replug the board to wake the screen ...
#   Ctrl + ]  to quit the log viewer

# edit a face clip
Open tools\face_editor.html in your browser → animate → Export → Download .json
Save into data\clips\  (overwrite an existing clip to iterate fast)
Re-flash with the line above

# live tweaks in the log window (no re-flash)
say hello buddy      settings      set sensitivity 0.6      reload
```
