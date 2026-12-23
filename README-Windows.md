# AstroZip — Windows installation and quick start

[中文安装说明](README-Windows.zh-CN.md)

## Download and run

1. Open [GitHub Releases](https://github.com/JoshuaShaw/AstroZip/releases) and download the **windows-x64.zip** asset. The source ZIP is for building the program.
2. Extract the entire ZIP to a permanent, writable folder, for example `D:\Applications\AstroZip`. Do not run from inside the ZIP.
3. Double-click **astrozip_gui.exe**. The Qt GUI ZIP includes its runtime DLLs and plugins. Normal use does not require Qt, a compiler, Python, Conda, the Windows SDK or administrator privileges.
4. Keep all supplied DLLs and subfolders, including `platforms`, beside the EXEs. Also keep `astrozip_shell.dll`, the scripts and the `shell_package` folder together. Menu registration records this actual directory.

This preview is unsigned. Check that your download came from the project release page; a Windows publisher warning is expected for an unsigned build. Explorer integration below is a Windows 11 development feature, not a finished consumer installer.

## Compress or decompress

1. Click **Browse...** to select a file or folder, or drag one item into the window.
2. Choose **Compress to .az** or **Decompress .az**. Folders are processed recursively.
3. To keep the inputs, **uncheck Delete source after check before starting**. It is checked by default: compression deletes originals; decompression deletes source archives after verification. **After batch** defers deletion until the batch succeeds.
4. Leave **Threads** and **File jobs** at **0** for automatic scheduling. **Preview only** previews without changing files.
5. Click **Start**. **Cancel** requests cooperative cancellation; work already completed is not rolled back.

Quick checks sample existing file/archive pairs; they are not a full comparison. Newly created outputs still undergo mandatory full verification. Existing-target conflicts can require an answer.
The percentage counts completed files, not bytes or time remaining. Scanning can show an indeterminate bar.
**Close on success** is checked by default; uncheck it to review the completed log or use **Save log...**. Errors, cancellation and previews leave the window open.

## Clean up verified file/archive pairs

The **Operation** list also offers **Verify & delete .az files** and **Verify & delete original files**.
Choose a file or folder, select the side to delete, and optionally use **Preview only**
first. Cleanup always performs a **Full** decode-and-compare check of each pair.
The conversion deletion checkbox and Quick/Normal settings do not control cleanup.

- **Verify & delete .az files** keeps the matching original/restored files.
- **Verify & delete original files** keeps the matching .az archives.
- Files without a matching counterpart are retained. Unsupported files and links
  are not deleted.
- The current fail-closed batch behavior is preserved: a preflight or pair
  verification error prevents all deletion. Before deleting, file identity and
  read-only state are rechecked; deletion stops on a guard/removal failure.
- Confirm the CLI question after verification before any deletion occurs.
  Deleted files are not moved to the Recycle Bin.
- Cleanup follows **Close on success**: a successful run with a complete report and
  zero retained items closes when checked. Uncheck it to keep the result visible.
  Preview, cancellation, errors, missing reports or any retained items keep the
  window open. The final **CLEANUP RETAINED / NOT PROCESSED**
  section lists the absolute paths and reasons for files left behind, including
  a declined/cancelled run. An incomplete scan is explicitly marked; files in
  unvisited subfolders cannot be individually inventoried.
- A complete UTF-8 cleanup log is saved in the Windows temporary directory.
  Its exact path appears at the start and end of the GUI log. Use that file for
  large inventories; **Save log...** exports only the bounded visible window log.

## Optional Windows 11 right-click menu

Ordinary GUI use works without this integration. This preview's **Install menu** requires **Windows PowerShell 5.1** and Windows SDK **MakeAppx / SignTool**. If those tools are missing, use the GUI directly or install the Windows SDK (also available through Visual Studio Build Tools).

1. Put the whole extracted folder in its final location and close other AstroZip windows.
2. Open the GUI and click **Install menu**. The GUI closes and a PowerShell window opens.
3. On first installation, approve the UAC prompt if you intend to install the integration. The script creates a local development signing certificate and trusts its public certificate in **LocalMachine\TrustedPeople**; it does not add a trusted root CA. Declining stops installation.
4. Wait for **Installed: right-click a file or folder -> AstroZip -> six actions.** The PowerShell window stays open after completion; it can then be closed.
5. Right-click one file or folder and expand **AstroZip**. If Explorer has cached the old menu, sign out and back in after saving your work.

| Menu action | Behavior |
| --- | --- |
| Compress... | Opens compression settings; waits for Start. |
| Decompress... | Opens decompression settings; waits for Start. |
| Compress and start | Opens the window and starts compression immediately. |
| Decompress and start | Opens the window and starts decompression immediately. |
| Verify & delete .az files... | Opens archive cleanup settings; waits for Start. |
| Verify & delete original files... | Opens original/restored-file cleanup settings; waits for Start. |

The two cleanup entries never start automatically. They select Full verification and wait for Start, followed by a deletion confirmation.

Immediate-start actions use the defaults, including source deletion after the successful batch. They skip the initial generic GUI deletion confirmation; conflict and other core confirmation questions can still appear. Choose the settings action when you want to keep sources or change options. Select only one file or folder per invocation.

## Remove the menu, move, update or uninstall

- **Remove menu:** open the GUI from the registered location and click **Remove menu**. The GUI closes while PowerShell unregisters the menu. Wait for **AstroZip Explorer menu removed. The app and local signing certificate are retained.**, then close PowerShell. Windows package removal can take a few minutes; the initial deployment banner alone does not indicate completion.
- **Move or rename the folder:** remove the menu first, move the entire folder, then install the menu again from the new location. Moving files does not update the registered path.
- **Update:** remove the menu and close AstroZip before replacing the application files; keep the complete matching release together, then reinstall the menu. Keep the old version separately if needed.
- **Uninstall:** remove the menu first, then delete the extracted application folder. If no menu was installed, simply delete the folder. Menu removal retains the local signing certificate.
- If the folder was already moved, restore it to its original location and remove the menu there before moving it again.

If registration fails, retain the PowerShell error text and report it in [GitHub Issues](https://github.com/JoshuaShaw/AstroZip/issues). For a suspected removal hang, check registration in PowerShell:

```powershell
Get-AppxPackage -Name AstroZip.Shell
```

No output means the current user's modern AstroZip menu package is no longer registered. Explorer may still cache a previous menu.

## Command line

From the extracted application folder, retain inputs with:

```powershell
.\astrozip.exe "D:\AstroData" -c --keep
.\astrozip.exe "D:\AstroData" -d --keep
```

Keep the included LICENSE, THIRD_PARTY_NOTICES.md and dependency license files with the application.

## Building the shared GUI

Developers need the shared MSVC x64 Qt SDK; Qt Creator is optional. See [README-Desktop.md](README-Desktop.md). Existing release users only extract the complete ZIP.
