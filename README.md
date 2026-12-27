# mllauncher

![The menu with a search box, and the last used apps with their icons below it](pictures/apps.png)

Built on the belief that old hardware isn't the problem. New software is.

Made to be smooth, fast and light.

No nice-to-haves, no extensions, and definitely no HTML.

"An animated background that changes with the time of day? That's a nice-to-have!"

Not for me, it isn't.

![The background from morning to night: light blue, deep blue, copper, and then red](pictures/day.png)

Drawn on the CPU to save memory.

## Limited Scope/Features

* App list with icons, and the last used ones ready when it opens
* File search. Hidden files stay hidden.

  ![Typing budget finds three files, each with its icon and folder](pictures/files.png)

* Clipboard history, on disk. You choose the words that never get stored.

  ![Typing clip lists four copied texts, the newest first](pictures/clipboard.png)

* Inline calculator

  ![Typing (120 + 30) * 4 - 15% shows = 510 next to it](pictures/calculator.png)

* Currency conversion

  ![Typing 100 usd to aed shows 367.27 AED](pictures/currency.png)

* Time zone conversion

  ![Typing 3pm new york to tokyo shows 05:00 in Tokyo, the next day](pictures/time_zones.png)

* Dates and units

  ![Typing days until 25 dec shows = 290 days](pictures/dates.png)

  ![Typing 6 ft to cm shows = 182.88 cm](pictures/units.png)

* A text box that works like a text box. Select, copy, paste, click.

  ![One word of the typed text is selected](pictures/text_box.png)

* Dark mode, light mode, or whatever the Mac does. Just type it.

  ![Typing mode lists dark mode, light mode, and the same as the Mac, here in the light look](pictures/look.png)

* Starts at login

Press Command+Space to open it. Spotlight uses the same keys, so turn off its shortcut first, in
System Settings > Keyboard > Keyboard Shortcuts. To build it:

```sh
brew install cmake ninja sdl3 sdl3_ttf
cmake --preset release && cmake --build --preset release
open build/release/mllauncher.app
```

## Why C++

* Mature. Decades of real use.
* Talks straight to SDL and macOS. No wrappers.
* The whole build is about 15 MB.
* Code I can actually read and understand.

### Security

* It does few things. A door that doesn't exist can't be broken down.
* No manual new or delete.
* Warnings stop the build.
* Tests run under a memory checker.

Found a real memory bug? Make it better and open a PR. Fix, don't complain.

Found an opinion? Keep it.
