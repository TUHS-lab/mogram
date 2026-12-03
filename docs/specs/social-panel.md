# Social panel

## Assumptions

- The chat toolbar button keeps its existing left-click open and close action. The right-click menu changes the service.
- The choice is a local client preference. TikTok stays the default.

## Acceptance criteria

- The menu offers TikTok, Twitter (X), and YouTube Shorts. The button and panel title identify the selected service.
- Selecting another service replaces the open panel in place. Selecting a service with the panel closed keeps it closed until the next left click.
- The choice survives a client restart. The `social.service` setting uses 0 for TikTok, 1 for Twitter (X), and 2 for YouTube Shorts. Missing or invalid values fall back to TikTok.
- Each service opens its own HTTPS site. The panel blocks popups and navigation to unrelated domains.
