# Install MarioParty2Pad on an iPad

MarioParty2Pad is currently an unsigned developer-preview IPA. AltStore
Classic signs it with your Apple ID so it can run on your own device. No
jailbreak and no JIT are required.

The public repository currently ships source and this guide only. Download an
IPA only from the repository's official **Releases** section after an
authorized preview is posted; no public IPA is available while the upstream
redistribution review is unresolved.

The process has three parts: install AltStore once, install MarioParty2Pad,
then choose your ROM.

## Part 1: install AltStore Classic

### Windows

1. Install iTunes and iCloud **directly from Apple**, not from the Microsoft
   Store. This distinction prevents the most common AltServer failure.
2. Download and install [AltServer for Windows](https://altstore.io/).
3. Start AltServer using **Run as administrator**. Its diamond icon appears by
   the clock; use the `^` button if it is hidden.
4. Connect the unlocked iPad by USB and tap **Trust** on both the
   device and computer when asked.
5. Open iTunes, select the device, enable **Sync with this iPhone/iPad over
   Wi-Fi**, and click **Apply**.
6. Click the AltServer icon → **Install AltStore** → your device. Enter the
   Apple ID that will sign your personal copy.

Use [AltStore's official Windows instructions](https://faq.altstore.io/altstore-classic/how-to-install-altstore-windows)
if any label looks different on your version of Windows.

### macOS

1. Download [AltServer for macOS](https://altstore.io/), move it to
   Applications, and open it.
2. Connect the unlocked iPad by USB and tap **Trust** when asked.
3. In Finder, select the device and enable **Show this iPhone/iPad when on
   Wi-Fi**, then click **Apply**.
4. Click the AltServer icon in the menu bar → **Install AltStore** → your
   device. Enter the Apple ID that will sign your personal copy.

Use [AltStore's official macOS instructions](https://faq.altstore.io/altstore-classic/how-to-install-altstore-macos)
if any label looks different on your version of macOS.

### Finish on the iPad

1. Open **Settings → General → VPN & Device Management**. Select the profile
   containing your Apple ID and tap **Trust**.
2. Open **Settings → Privacy & Security → Developer Mode**, turn it on, and
   follow the restart/confirmation prompt.
3. Open AltStore once and sign in with the same Apple ID if it asks.

## Part 2: install MarioParty2Pad

1. Download the release file whose name ends in `-unsigned.ipa` and save it in
   Files. Do not unzip the IPA.
2. Keep AltServer running. Leave the device connected by USB for the most
   reliable first installation.
3. On the device, open **AltStore → My Apps**, tap **+**, and select the
   MarioParty2Pad IPA.
4. Wait until **MarioParty2Pad** appears in My Apps and on the Home Screen.

The published IPA contains no developer certificate or provisioning profile.
AltStore adds your personal signature during installation.

## Part 3: choose the game

First put your own legally acquired ROM somewhere visible in the iPad's
**Files** app. Use whichever one of these matches your situation:

- **Already on the iPad:** a file downloaded in Safari is normally under
  **Files → Browse → Downloads**. A file saved from Mail or Messages is in the
  folder you chose when you tapped **Save to Files**.
- **On any Windows or Mac computer (easiest):** open
  [iCloud Drive](https://www.icloud.com/iclouddrive/) in a browser, sign in,
  and upload the `.z64` or `.zip`. On the iPad it appears under
  **Files → Browse → iCloud Drive**. OneDrive, Dropbox, and Google Drive also
  work after their iPad app is enabled under **Files → Browse**.
- **On a nearby Mac:** AirDrop the file to the iPad and choose **Save to
  Files**.
- **Windows USB, no cloud:** connect the iPad, open **Apple Devices → Files →
  Mario Party 2 Pad → Add File**, and add the `.z64` or `.zip`. Reopen the app
  and choose the file under **On My iPad → Mario Party 2 Pad**.
- **Mac USB, no cloud:** connect the iPad, open **Finder → iPad → Files**, and
  drag the file onto **Mario Party 2 Pad**. Reopen the app and choose it under
  **On My iPad → Mario Party 2 Pad**.

Do not upload or share a ROM publicly. MarioParty2Pad never supplies a ROM or
links to one.

Then import it:

1. Have your own legally acquired, unmodified **Mario Party 2 USA** ROM in
   Files. It may be a `.z64` file or the `.zip` containing it.
2. Open **MarioParty2Pad** and tap **Choose ROM**.
3. Select the `.z64` or `.zip`.
4. Wait for **ROM verified**. The game starts automatically.

The app searches ZIP files itself. You do not need to unzip, rename, or move
the ROM into a special folder. Wrong games and modified revisions are rejected
before anything is installed. The ROM remains on the device and is never
uploaded.

## Connect controllers

1. Open **Settings → Bluetooth** and pair each controller.
2. Connect controllers before opening MarioParty2Pad.
3. Open the app's **Controllers** panel to confirm Player 1 through Player 4.
4. Choose the same number of human players inside Mario Party 2.

## Keep the app working

With an ordinary Apple ID, AltStore apps expire after seven days. Before that
happens, put the device and AltServer computer on the same Wi-Fi—or connect
USB—then open **AltStore → My Apps → Refresh All**.

For an update, install the new IPA over the old one. **Never delete the old app
first.** Deleting it removes the app container, including the imported ROM and
potentially its saves.

## Fast troubleshooting

| What you see | Exact fix |
|---|---|
| AltStore cannot find AltServer | Unlock the device, connect USB, start AltServer as administrator on Windows, and try again. |
| AltStore sign-in hangs on Windows | Confirm iTunes and iCloud came directly from Apple and that both are running. |
| “Developer Mode Required” | Settings → Privacy & Security → Developer Mode; enable it and restart. |
| MarioParty2Pad says the ROM is unsupported | Select an unmodified USA Mario Party 2 ROM. Other regions, revisions, hacks, and Mario Party 1/3 will not work. |
| The ROM is inside a ZIP | Select the ZIP directly; the app extracts and verifies the correct 32 MiB ROM itself. |
| The app is no longer available after several days | Open AltServer, connect the device, then refresh the app in AltStore. |
| Installing an update removed the game | Re-import the ROM. In the future, install updates over the existing app without deleting it. |

AltStore's current limits and refresh behavior are documented in its
[Getting Started guide](https://faq.altstore.io/altstore-classic/your-altstore).
