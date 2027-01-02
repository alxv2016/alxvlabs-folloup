# FolloUp

FolloUp, by ALXV Labs, on Seeed Studio's reTerminal Sticky (V1.0 or V2.0, one image): a voice-first capture companion on always-on e-paper: hold OK to record an Idea, a To-do or a Note, or say "Hey Sticky" to record a Note hands-free. Gemini transcribes and summarizes your recordings, your microSD card keeps them, and the follow-ups that matter stay in view as Stickies. Home opens Follow-ups, Summaries, Vibe check, Notes and To-dos. It speaks English and Simplified Chinese.

Use Chrome or Edge on a computer: the page talks to the reTerminal Sticky over Web Serial. Click Connect, pick the reTerminal Sticky's port, the WCH one, `cu.wchusbserial…` on a Mac, and wait for it to restart into FolloUp. Its USB-C goes through a WCH CH343P USB-serial chip; if no port appears, install WCH's CH34x driver.

This one-click flash erases the whole reTerminal Sticky first, NVS with it: the language goes back to English until it is chosen again, the time zone goes back to Eastern Time until it is saved again on Time, a time set by hand stops holding against the network, which sets the clock at the next join, the Wi-Fi network is forgotten until it is joined again on the Wi-Fi screen, the access point gets a new password, shown in Settings, the next time it is turned on, the Gemini key is forgotten until it is entered again, Mic and Wake word turn back on in Settings, the reminder to archive older recordings shows again once 25 can be archived, the reminder to scan a card not seen before shows once more, and Welcome opens at the next boot as at a first run. To update without erasing, write the three files on Launchpad's DIY page, which erases nothing: [the steps](https://github.com/alxv2016/alxvlabs-folloup/blob/main/dist/README.md).

Version 1.0.0 (8a5513a), ESP-IDF v6.1.1.
