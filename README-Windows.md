# AstroZip — Windows installation and quick start

[中文安装说明](README-Windows.zh-CN.md)

## Download and run

1. Open [GitHub Releases](https://github.com/JoshuaShaw/AstroZip/releases) and download the **windows-x64.zip** asset. The source ZIP is for building the program.
2. Extract the entire ZIP to a permanent, writable folder, for example `D:\Applications\AstroZip`. Do not run from inside the ZIP.
3. Double-click **astrozip_gui.exe**. Normal compression and decompression do not require a compiler, Python, Conda, the Windows SDK or administrator privileges.
4. Keep both EXEs, `astrozip_shell.dll`, the scripts and the `shell_package` folder together. Menu registration records this actual directory.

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

## Optional Windows 11 right-click menu

Ordinary GUI use works without this integration. This preview's **Install menu** requires **Windows PowerShell 5.1** and Windows SDK **MakeAppx / SignTool**. If those tools are missing, use the GUI directly or install the Windows SDK (also available through Visual Studio Build Tools).

1. Put the whole extracted folder in its final location and close other AstroZip windows.
2. Open the GUI and click **Install menu**. The GUI closes and a PowerShell window opens.
3. On first installation, approve the UAC prompt if you intend to install the integration. The script creates a local development signing certificate and trusts its public certificate in **LocalMachine\TrustedPeople**; it does not add a trusted root CA. Declining stops installation.
4. Wait for **Installed: right-click a file or folder -> AstroZip -> four actions.** The PowerShell window stays open after completion; it can then be closed.
5. Right-click one file or folder and expand **AstroZip**. If Explorer has cached the old menu, sign out and back in after saving your work.

| Menu action | Behavior |
| --- | --- |
| Compress... | Opens compression settings; waits for Start. |
| Decompress... | Opens decompression settings; waits for Start. |
| Compress and start | Opens the window and starts compression immediately. |
| Decompress and start | Opens the window and starts decompression immediately. |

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
