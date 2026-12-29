<img src="resources/luma.svg" alt="Luma Chat" width="88">

# Luma Chat

**Native Windows chat for Twitch, YouTube, Kick and TikTok.** Built with C++ and Qt. Luma is an independent fork of [Moltorino 15.5.1](https://github.com/EEVA-inc/Moltorino/tree/5af39aa5d1b5ab92ba168a56fadd822ce9550537), [Chatterino7](https://github.com/SevenTV/chatterino7) and [Chatterino](https://github.com/Chatterino/chatterino2).

## Getting started

Run `Luma-Chat-1.0.0-x64.msi` on 64-bit Windows 10 version 1809 or later, including Windows 11. The installer installs for the current user and adds a Start menu shortcut. The desktop shortcut is optional. Setup requires the [Microsoft Visual C++ x64 runtime](https://aka.ms/vc14/vc_redist.x64.exe) version 14.44 or newer. Some embedded views also use [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/).

1. Click **+** to open a channel. Use the folder button to group channels.
2. Open **Settings → Accounts** for chat sign-in. Use **Authentication** to manage access to pins, polls, predictions and channel points.
3. Click the pulse icon to open **Activity**. Filter by channel or event type and click an event to open its chat.
4. In **Essentials**, choose your theme, zoom, timestamps, animations and highlights for moderators and links. Turn on **Advanced settings** to see every page.

The composer shows **Subscribers only** when Twitch reports that your account needs a subscription. Drafts stay editable. Luma keeps its profile separate from Moltorino. Open **Settings → About → Settings folder** to find it.

## Updates and support

Updates are manual. Close Luma before installing a newer package. The upstream auto-updater is disabled. The installers are built separately from this source repository.

For bug reports, use **Settings → About → Copy build info** and describe how to reproduce the problem in [Issues](https://github.com/archie294/luma-chat/issues). Keep credentials, chat logs and personal settings out of reports.

## Building from source

```powershell
git clone --recurse-submodules https://github.com/archie294/luma-chat.git
Set-Location luma-chat
```

Follow [the Windows build and packaging notes](packaging/windows/BUILDING.md). The tree includes WiX MSI and Inno Setup definitions. The older platform guides and changelogs document the upstream projects.

## License and credits

Luma Chat is maintained by [archie294](https://github.com/archie294). See the [MIT license](LICENSE), [license texts](LICENSES), [third-party notices](resources/licenses) and [contributors](resources/contributors.txt). Bundled libraries, tools and artwork retain their respective licenses. The app is independent of the upstream projects and streaming platforms.
