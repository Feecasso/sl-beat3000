# FL Studio 12.1 workflow parity checklist

This is a **behavior-level** inventory compiled from public Image-Line documentation, 2014–2015 manual snapshots, release notes, and contemporary reviews. Nothing here came from executing FL Studio, unpacking an installer, or copying artwork, sounds, presets, or code. It records what a user can do, then maps that behavior to this implementation. It is not a compatibility claim.

Status values: **yes** = usable native equivalent, **partial** = some of the behavior exists, **no** = not implemented, **model** = data/serialization exists but no editor or renderer yet.

## 1. Shell, transport, and window system

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Channel Rack `F6`, Piano Roll `F7`, Playlist `F5`, Mixer `F9` | yes | Single window with switchable workspaces, not detachable panes |
| Plugin Picker `F8`, Settings `F10`, Song Info `F11` | no | No plugin host or settings dialog yet |
| Movable, resizable, dockable, snapping panels | partial | One resizable window; no docking or detachment |
| Menu bar FILE/EDIT/ADD/PATTERNS/VIEW/OPTIONS/TOOLS/HELP | partial | Custom FILE/EDIT/PAT/VIEW/OPTIONS/TOOLS/HELP strip with working actions; no ADD menu or platform-native menu bar |
| Play/stop/pause, record, rewind, fast-forward | partial | Play/stop/restart; no pause, record, or fast-forward |
| Pattern/Song mode, metronome, precount, recording filter | partial | Pattern/Song mode; no metronome or precount |
| Snap/quantize controls and pattern selector | partial | Pattern selector and step-resolution control; no snap menu, quantize command, or scale tools |
| `Ctrl+Shift+H` reset arrangement | no | — |

## 2. Channel Rack and Step Sequencer

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Global channel list shared by patterns | yes | Global rack; patterns own note data |
| Up to 999 patterns, 4–64 steps | partial | 32 patterns, 4–64 steps |
| Toggle steps with left click, erase/mute with right click | yes | Left toggles; right cycles velocity; wheel adjusts velocity |
| Steps and piano-roll notes are the same data | yes | A step is a one-step note at the channel's base pitch |
| Per-channel swing | partial | Per-pattern swing, 0–60% |
| Channel options, sample history, mixer-track assignment selector | partial | Instrument selector, pan, gain, and mixer routing in backend; no channel settings dialog |
| Large `+` add-channel button | yes | `+ CHANNEL` button, up to 32 channels |

## 3. Piano Roll

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Pitch vertical, time horizontal, zoom, snap, scale/key tools | partial | 36 visible rows, 18–40 px horizontal zoom, step-resolution control; no snap menu or scale/key tools |
| Draw, paint, slice, delete, select tools | partial | Click draws/moves, right-click/Shift-click erases; no paint/slice/select tools |
| Drag to resize notes | partial | Length set by API/tests; UI places two-step notes and can change pitch |
| Ghost notes from other channels | yes | Brown ghost cells for other channels |
| Time markers, stamp tool, overlap macros | no | — |
| `Ctrl+B` duplicate, `Shift+Q` quantize, color/group/invert selection | no | Pattern duplicate exists (`CPY`), note-level shortcuts do not |

## 4. Playlist

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Universal clip tracks holding pattern, audio, automation clips | partial | Pattern and automation clips are editable; audio clips are serialization-only |
| Clips behave like notes: place, move, resize, copy, color, group | partial | Place, extend, resize, mute, remove, color by pattern; no drag/copy/group |
| Playlist tracks are independent of mixer routing | partial | Clips live on insert tracks; they do not redefine channel routing |
| Track mode with automatic channel/playlist/mixer grouping | no | — |
| Tools, snap, zoom, nudge, open source, properties | partial | Bar zoom buttons; wheel resize; no tool palette, snap, or properties |
| Multiple-stem audio drops | no | — |

## 5. Mixer

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Master + insert tracks, faders, pan, meters, mute/solo | yes | Master + 4 default inserts, vertical faders, pan knobs, live meters, M/S |
| 103 inserts, six layouts, three docks, multi-fader adjust | partial | 32 tracks, one fixed layout, no docking or multi-select |
| Per-track FX slots, sends, sidechains, PDC, grouping | model | Eight reserved FX slot IDs per track; no DSP, sends, sidechains, PDC, or grouping |
| Hardware input/output and record arm | no | — |
| Track naming/colorization | yes | Double-click a strip name to rename; color stripes and master highlighting are drawn in QML |

## 6. Browser, plugins, settings

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Browser with project/files/plugins/favorites tabs | partial | Filterable sidebar lists patterns and channels; no file/plugin/favorites tabs |
| Drag from OS/browser into project | no | — |
| Plugin Manager scan/verify/classify/info tab | no | — |
| Audio/MIDI/File/Project settings pages | no | Fixed 48 kHz PipeWire output; no settings dialog |

## 7. Project, audio, and export

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Native project save/archive | yes | Strict `.slb` v4 JSON with atomic writes and v1/v2/v3 migration |
| WAV/MP3/OGG/MIDI export | partial | Deterministic 48 kHz PCM16 WAV only |
| FLAC import | no | — |
| Non-real-time render with explicit overwrite policy | yes | Rendered by the same `Engine`; confirm before overwrite |

## 8. Recording

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Audio, MIDI/notes, automation, and performance clips | no | No recording path exists |
| Recording filter, precount, wait-for-input, overdub | no | — |

## 9. Automation

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Automation clips linked to controls, LFO/multiply modes | partial | Real interpolated clips for mixer volume/pan and channel gain/pan, with graph editor and offline/live parity; no LFO or multiply modes |
| Right-click a control to create a clip / Last tweaked | no | — |

## 10. Performance Mode

| FL 12.1 behavior | Status here | Notes |
|---|---|---|
| Performance zone before start marker, clip triggering | no | — |
| Record triggered clips, controller/typing keyboard input | no | — |

## Priority order for the next milestones

1. Recording (audio and MIDI) plus metronome/precount and recording filter.
2. Sample import with clean-room time stretch/pitch shift and audio clips in the Playlist.
3. Automation depth: LFO/multiply modes, create-from-control, and more target parameters.
4. Native effects (EQ, filters, delay, reverb, compression) with PDC, then LV2 hosting after license/tool approval.
5. Settings dialog, browser improvements, plugin manager, and performance mode.
6. FLP importer only as a research-gated, read-only feature with user-owned fixtures.

## Public sources

- Image-Line, workflow: <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_workflow.htm>
- Image-Line FL Help, toolbar/panels: <http://image-line.com/support/FLHelp/html/toolbar_panels.htm>
- 2015 snapshot, shortcuts: <https://web.archive.org/web/20150729214003/http://www.image-line.com/support/FLHelp/html/basics_shortcuts.htm>
- Channel Rack: <http://image-line.com/support/FLHelp/html/channelrack.htm>
- Piano Roll: <http://image-line.com/support/FLHelp/html/pianoroll.htm>
- Playlist: <http://image-line.com/support/FLHelp/html/playlist.htm>
- 2015 snapshot, mixer: <https://web.archive.org/web/20150905071647/http://www.image-line.com/support/FLHelp/html/mixer.htm>
- Browser: <http://image-line.com/support/FLHelp/html/browser.htm>
- 2015 snapshot, plugin manager: <https://web.archive.org/web/20150823021522/http://www.image-line.com/support/FLHelp/html/envsettings_files.htm>
- FL Studio 12 announcement: <https://www.image-line.com/fl-studio-news/announcing-fl-studio-12>
- FL Studio 12.1 release: <https://image-line.com/fl-studio-news/fl-studio-12-1-release>
- FL Studio 12.1 beta: <https://image-line.com/fl-studio-news/fl-studio-12-1>
- MusicTech FL Studio 12 review: <https://musictech.com/reviews/fl-studio-12-review>
- Automation clips: <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/playlist_automationclip.htm>
- Performance mode: <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/playlist_performance.htm>
- Recording: <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/recording_audio.htm>, <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/recording_scores.htm>
- Save/export formats: <http://image-line.com/support/FLHelp/html/fformats_save_export.htm>
- Settings: <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings_audio.htm>, <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings_midi.htm>, <https://image-line.com/fl-studio-learning/fl-studio-online-manual/html/songsettings_settings.htm>
