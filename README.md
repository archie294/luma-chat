<img src="resources/luma.svg" alt="Luma Chat" width="88">

# Luma Chat

**Native Windows chat for Twitch, YouTube, Kick and TikTok.** Built with C++ and Qt. Luma is an independent fork of [Moltorino 15.5.1](https://github.com/EEVA-inc/Moltorino/tree/5af39aa5d1b5ab92ba168a56fadd822ce9550537), [Chatterino7](https://github.com/SevenTV/chatterino7) and [Chatterino](https://github.com/Chatterino/chatterino2).

## Getting started

Download the [latest Windows release](https://github.com/archie294/luma-chat/releases/latest). For a new installation, run the x64 MSI on 64-bit Windows 10 version 1809 or later, including Windows 11. It installs for the current user and adds a Start menu shortcut. The desktop shortcut is optional. Setup requires the [Microsoft Visual C++ x64 runtime](https://aka.ms/vc14/vc_redist.x64.exe) version 14.44 or newer. Some embedded views also use [WebView2](https://developer.microsoft.com/microsoft-edge/webview2/).

1. Click **+** to open a channel. Use the folder button to group channels.
2. Open **Settings → Accounts** for chat sign-in. Use **Authentication** to manage access to pins, polls, predictions and channel points.
3. Click the pulse icon to open **Activity**. Filter by channel or event type and click an event to open its chat.
4. In **Essentials**, choose your theme, zoom, timestamps, animations and chat highlights. Turn on **Advanced settings** to see every page.

### Activity and chat highlights

Expand **Settings → Essentials → Activity events** to choose which events appear in your feed. Twitch subscriptions and resubs, single gifts, gift bundles, cheers and raids come from notices received for open channels. Follows require broadcaster or moderator access with Twitch's `moderator:read:followers` permission. Activity shows the events Luma receives while the feed is active and can restore some recent events from chat history.

Moderator messages use teal, links use violet and messages with Bits use gold. You can turn each highlight on or off independently in **Essentials**. A message can show all three colors. The Bits switch recognizes Twitch cheers and messages with a Bits-priced reward. Typing “Cheer100” or wearing a Bits badge won't trigger it. Highlight switches leave your feed and notification settings alone.

The composer shows **Subscribers only** when Twitch reports that your account needs a subscription. Drafts stay editable. Luma keeps its profile separate from Moltorino. Open **Settings → About → Settings folder** to find it.

## Updates and support

Starting with **v1.1.0**, go to **Settings → About → Check for updates**. Luma checks this repository's latest stable GitHub release when you click the button. It skips drafts, prereleases and older versions. No GitHub sign-in is needed.

1. Choose **Download update**. You can keep chatting or cancel while it downloads.
2. Luma checks the file size and SHA-256 against GitHub's release metadata. Save any drafts before continuing.
3. Choose **Open installer** for an MSI or EXE installation, then complete Windows setup and reopen Luma. For an extracted ZIP, choose **Install and restart**. This replaces the managed app files in the writable app folder and reopens Luma.

If you're using v1.0.0, close Luma and install v1.1.0 manually once. Use the same package type you used originally. The app stays independent of Moltorino's updater.

For bug reports, use **Settings → About → Copy build info** and describe how to reproduce the problem in [Issues](https://github.com/archie294/luma-chat/issues). Keep credentials, chat logs and personal settings out of reports.

## Building from source

```powershell
git clone --recurse-submodules https://github.com/archie294/luma-chat.git
Set-Location luma-chat
```

Follow [the Windows build and packaging notes](packaging/windows/BUILDING.md). The tree includes WiX MSI and Inno Setup definitions. The older platform guides and changelogs document the upstream projects.

## License and credits

Luma Chat is maintained by [archie294](https://github.com/archie294). See the [MIT license](LICENSE), [license texts](LICENSES), [third-party notices](resources/licenses) and [contributors](resources/contributors.txt). Bundled libraries, tools and artwork retain their respective licenses. The app is independent of the upstream projects and streaming platforms.
