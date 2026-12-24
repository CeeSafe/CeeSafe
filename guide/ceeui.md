# CeeUI: a UI toolkit in CeeSafe

[CeeUI](https://github.com/CeeSafe/CeeUI) is a UI toolkit written in CeeSafe, for macOS, Windows, Linux, iOS, Android
and the web. An app is written in views with SwiftUI's names, or as plain calls with Tailwind-style styles, and the two
mix. It needs nothing installed but `ceesafec` and the system's C compiler.

It began as ClayWind, a port of a C toolkit built on the layout model of
[Clay by Nic Barker](https://github.com/nicbarker/clay), and was renamed when it had grown well past that. It is a
working example of what CeeSafe is for: a program that does everything itself, from layout to pixels.

![The CeeUI demo: two charts over a sortable table of 10,000 orders](https://raw.githubusercontent.com/CeeSafe/CeeUI/main/docs/data.png)

## What an app looks like

A window is a function. It reads the app's state and says what to show, and a press runs a block that changes the
state.

<!-- ceesafe: skip -->
```ceesafe
import ceeui;

public struct Contacts {
    public online: bool;
    public calls: u32;
}

@builder public fn contactsView(ui: borrow mut Ui, app: borrow mut Contacts) {
    VStack {
        Text("Contacts").title2().bold();
        Toggle("Online", mut app.online);
        Divider();
        for (name in ["Ada Lovelace", "Grace Hopper", "Katherine Johnson"]) {
            HStack {
                Text(name);
                Spacer();
                Button("Call") { app.calls += 1; }
            }
                .maxWidth();
        }
    }
        .leading()
        .maxWidth()
        .maxHeight()
        .padding(20.0)
        .spacing(12.0)
        .foregroundColor(SLATE_100)
        .background(SLATE_900);
}
```

![The window this code draws: a title, a switch, and three names with a Call button each](https://raw.githubusercontent.com/CeeSafe/CeeUI/main/docs/contacts.png)

A control borrows the field it changes, `mut app.online`, where SwiftUI takes `$online`, and there is no `@State`. CeeUI
is immediate mode: the function runs again when something changes, so there are no widgets to keep in step with the
data. An idle window runs no frames.

If you know SwiftUI, start with
[Coming from SwiftUI](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/swiftui.md), which goes through it name by
name and lists what is not there yet.

## What it does

- **Views:** SwiftUI's stacks, grids, lists, forms, navigation, tabs, sheets, alerts, controls, shapes and symbols, with
  animations and transitions.
- **Layout:** a port of Clay 0.14's layout engine, checked against the C original by a differential fuzzer. Flex
  rows and columns, grow and fit sizing, wrapping, floating elements, scrolling and transforms.
- **Rendering:** a software renderer written to match ThorVG's output, and GPU backends (Metal, Vulkan, Direct3D
  12) in the GPU host.
  - Anti-aliased paths, gradients, images, shadows, blur, filters and every CSS blend mode.
  - Only what changed between frames is redrawn, and the result is byte-identical to a full redraw.
- **Text:** TrueType and OpenType fonts read and rasterized by the toolkit itself: OpenType shaping, Indic scripts,
  Arabic joining, bidirectional lines, colour emoji, and the system's fonts as fallbacks.
- **Controls:** buttons, text fields and editors, sliders, tabs, dropdowns, lists, a virtual list, a data grid,
  charts, menus and tooltips, with focus and transitions.
- **Screen readers:** VoiceOver, NVDA, Orca and TalkBack read an app's controls, lists, tabs, menus and tables, and
  a web page gives them as ARIA.

## What it uses in CeeSafe

- **Windows:** lib/std's `Window` ([type-system.md §26.13](../spec/type-system.md)): AppKit, Win32, Wayland and
  X11, UIKit and Android. CeeUI's desktop host presents only the boxes that changed (`Window.presentChanged`), and
  tells a screen reader what a window holds (`Window.setAccessNodes`).
- **Regions:** the renderer and the UI borrow their memory from a `FixedBufferAllocator`, and the borrow checker
  tracks those loans across the whole frame.
- **Generic methods and `dyn` interfaces:** `Ui.endFrame<M: TextMetrics>` takes any text measurer, including the
  renderer's own font engine, and every host's `Platform` is passed as a `dyn Platform`.
- **Hosts on the standard library:** sockets and async I/O for a browser host (HTTP and WebSocket servers written in
  CeeSafe), the console for a terminal host, and threads for background work.
- **A C API:** the library built with `--emit lib`, with bindings for Swift, Kotlin and Rust.

Many language and library changes came from this work: generic methods, arrays of views and `dyn I` as a bound
(ADRs 0063 to 0070), and since then the window's text input, touch, safe areas, menus, file dialogs and
accessibility. CeeUI's `CEESAFE-FINDINGS.md` lists each finding and how it was resolved.

## Trying it

With [ceesafec](./installation.md), 0.95.119 or later, make an app from the template and run it, on macOS or Linux:

```sh
git clone https://github.com/CeeSafe/CeeUI
(cd CeeUI/ceeui-pack && ceesafec build)
CeeUI/ceeui-pack/out/ceeui_pack new tasks --ceeui CeeUI
cd tasks
ceesafec fetch
ceesafec build
out/tasks
```

A window opens with a list of tasks to add to, tick off and delete. Change it in `src/app.cee`.

The demo shows most of what CeeUI has, and builds on Windows too. From the folder you cloned CeeUI into:

```sh
cd CeeUI/ceeui-hosts/desktop
ceesafec build
./out/desktop
```

The same demo also runs headless (for screenshots and tests), in a browser (`ceeui-hosts/browser`), in a terminal
(`ceeui-hosts/terminal`), on phones and as a web page.

## CeeUI's own guide

The guide is in CeeUI's repository, and every example in it is compiled:

| Page | What it is for |
|---|---|
| [Getting started](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/getting-started.md) | A new app, step by step |
| [Views](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/views.md) | The views and their modifiers |
| [Coming from SwiftUI](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/swiftui.md) | SwiftUI's names, and what differs |
| [Styles](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/styles.md) | The Tailwind-style styles and themes |
| [Phones](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/phones.md) | iOS and Android: touch, the safe area, packing |
| [CeeUI for AI agents](https://github.com/CeeSafe/CeeUI/blob/main/site/guide/for-agents.md) | What a coding agent needs to write an app |
