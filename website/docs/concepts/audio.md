---
sidebar_position: 8
title: Audio
description: Sound effects, music and the PC speaker — how sound lives with the application, the three volumes, the formats, and a game's own codecs.
---

# Audio

A game makes three kinds of sound. A **sound effect** is short and fires often, a jump or a shot,
and the same effect may sound several times at once. **Music** is long and plays behind the game,
usually one track at a time. The **PC speaker** plays tones one after another, as the IBM PC's
built-in speaker did. The calls are free functions in `<neutrino/audio/audio.hh>`, which comes with
`<neutrino/neutrino.hh>`, and three owner types: `sound_effect`, `music_stream` and `pc_speaker`.
They are free functions because the application is effectively a singleton, as the scene calls
are. The engine plays everything through musac, which mixes the sounds on SDL's audio thread.

| Sound | Made by | Plays | Volume group |
|---|---|---|---|
| An effect: a jump, a shot, a click | `load_sfx` → `sound_effect` | once per `play()`, overlapping itself | effects |
| The background music | `play_music`, into the music slot | one track at a time, looping unless told otherwise; a track replaces the one before, crossfading over the fade time given | music |
| A track the game controls: an ambient loop, a layer of the music | `load_music` → `music_stream` | as the game says; several at once | music |
| Tones and tunes | `create_pc_speaker` → `pc_speaker` | queued square-wave tones, in order | effects |

## Audio lives with the application

The application opens the audio device as it starts, before `ready()`, and closes it at the very
end of shutdown: after every scene's `on_exit` and the application's `teardown()`, just before SDL
quits. So `ready()` can load sounds, and the scenes and `teardown()` can let them go while the
device is open. The device belongs to one run of the application, as the window does: an
application run again in the same process opens its own.

If no device can be opened, the game runs without sound. The engine logs it, `audio_active()` is
false, and every call that would make a sound does nothing: `load_sfx()` gives an effect that
plays nothing, `load_music()` and `create_pc_speaker()` give *inert* owners that accept every call
and do nothing, and the volumes are kept. The game's code needs no checks, and a machine with no
sound device, such as a build server, runs the same game. `audio_active()` is for code that would
do work only to be heard, such as building a bank of effects.

Outside a run there is no audio at all. Before the application starts and after it ends, the
volume setters do nothing and the getters give 1, `load_music()` and `create_pc_speaker()` give
inert owners (though `load_music()` still checks that it can read the file or the stream, as
[Errors](#errors) says), `play_music()` plays nothing, a music callback is not kept, and registering a codec
throws. A game loads its sounds in `ready()`, in a scene's `on_enter`, or later.

### Owners let go before the device closes

`sound_effect`, `music_stream` and `pc_speaker` are move-only owners. Destroying one stops what it
plays at once, and each must be destroyed while the device is open:

- **A scene's members** go with the scene, and at shutdown the scenes go first: there is nothing
  to do.
- **The application's members** are released in `teardown()`. Its destructor runs after the
  device has closed. A [Simplex](./simplex.md) program loads in `on_create()` and lets go in
  `on_destroy()`.

A default-constructed owner is inert, so a member can wait for its load:

```cpp
class my_game : public neutrino::application {
  protected:
    void ready() override {
        std::ifstream click(neutrino::program_folder() / "assets" / "click.wav", std::ios::binary);
        m_click = neutrino::load_sfx(click);
    }

    void teardown() override {
        m_click = neutrino::sound_effect{};   // while the device is open
    }

    std::unique_ptr <neutrino::base_scene> create_initial_scene() override;

  private:
    neutrino::sound_effect m_click;           // inert until ready() loads it
};
```

The files a game ships beside its program are found from `program_folder()`: see
[The game's files](./game-files.md#the-programs-folder). The calls that take a path take it as a
`std::string`, so a `std::filesystem::path` is given as `.string()`.

A sound stops with its owner. A menu scene that plays a click and pops itself in the same step
cuts the click off when the scene is destroyed. A sound that must outlive the scene that starts it
belongs to something that outlives the scene: the application, or the music slot.

## Sound effects

`load_sfx` takes a path or an `std::istream`, and the two keep the sound differently:

- **From a stream**, the bytes are read to the end during the call, and the stream may go
  afterwards. The first `play()` decodes them once, converted to the device's rate and channels,
  and keeps the result: that play, every later one and every overlapping one play the kept samples
  with no decoding. An effect that is never played is never decoded. A sound longer than 30
  seconds is not kept: it is decoded as it plays, on every play.
- **From a path**, the call only checks that the file opens. Every play decodes the file as it
  plays, with a file handle of its own for each channel that sounds at the same time.

Effects fire often and overlap, so the stream form suits them. The stream may be an
`std::ifstream`, or a `file_stream` from the engine's [file layer](./game-files.md#the-file-layer),
which is an `std::istream` and finds names in any case.

`play(volume, fade_time)` starts the effect on one of its idle channels, or on a new one, so an
effect played again while it sounds overlaps itself; the channels stay with the effect for later
plays. `volume` is a factor, 1 for the sound's own level; `play` does not clamp it, so keep it in
0 to 1. An effect plays once: it has no loop. `stop(fade_time)` stops every channel,
`is_playing()` says whether any of them sounds, and `on_finished(callback)` is called once for
each channel that ends.

```cpp
class level_scene : public neutrino::base_scene {
  public:
    void on_enter() override {
        std::ifstream jump(neutrino::program_folder() / "assets" / "jump.wav", std::ios::binary);
        m_jump = neutrino::load_sfx(jump);     // read here, decoded on the first play
    }

    void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
        if (in.pressed(neutrino::key::space)) {
            m_jump.play();                     // a jump during a jump overlaps it
        }
    }

    void render() override {}

  private:
    neutrino::sound_effect m_jump;
};
```

A sound that repeats until it is told to stop, an engine's hum or rain, is a `music_stream` that
loops ([below](#tracks-the-game-owns-music_stream)); its volume then follows the music group.

## Music

### The music slot

Most games play one background track at a time, so the application keeps one slot for it. The
slot is the application's, not a scene's: its track plays on across scene changes.

`play_music(path or stream, loop, fade_time)` plays a track in the slot; `loop` is true unless
given. A track already there fades out over `fade_time` while the new one fades in.
`stop_music`, `pause_music` and `resume_music` take a fade time too, and `resume_music` continues
where `pause_music` left off. `is_music_playing()` is true while a track plays and is not paused.
From a path the track is read from the file as it plays; from a stream the bytes are copied in
during the call, and the track plays from memory.

`on_music_finished(callback)` is called when a track that does not loop reaches its end, and
`on_music_looped(callback)` each time a looping one starts over. `stop_music()` and a track that
replaces another call neither. A callback replaces the one set before, and `{}` clears it. A
playlist plays the next track when one ends:

```cpp
using namespace std::chrono_literals;

class jukebox {
  public:
    void start() {
        neutrino::on_music_finished([this] { play_next(); });
        play_next();
    }

    void stop() {
        neutrino::on_music_finished({});   // before this object goes
        neutrino::stop_music(1s);
    }

  private:
    void play_next() {
        const std::string& name = m_tracks[m_next++ % m_tracks.size()];
        neutrino::play_music((neutrino::program_folder() / "assets" / name).string(), false);
    }

    std::vector <std::string> m_tracks{"title.ogg", "caves.xm", "boss.mid"};
    std::size_t m_next = 0;
};
```

### Tracks the game owns: `music_stream`

`load_music(path or stream)` opens a track that the caller owns, read as the slot's are. Several
play at once, each with its own volume factor: an ambient loop beside the music, or the layers of
one piece that the game fades in and out. A `music_stream` has `play(loop, fade_time)` (`loop` is
true unless given), `pause`, `resume` and `stop`, each with a fade time, `rewind()`,
`set_volume(v)` (clamped to 0 to 1), `is_playing()`, `is_paused()`, and `on_finished` and
`on_looped`, which are called as the slot's are.

`play()` on a stream that plays does nothing. `stop()` goes back to the start, so the next `play()`
begins again; `pause()` keeps the place, and `resume()`, not `play()`, continues from it. A track
that played to its end stays there: `rewind()` it before the next `play()`, or that `play()` is
silent and calls `on_finished` at once.

```cpp
using namespace std::chrono_literals;

void forest_scene::on_enter() {
    m_rain = neutrino::load_music((neutrino::program_folder() / "assets" / "rain.ogg").string());
    m_rain.set_volume(0.4f);
    m_rain.play(true, 2s);                 // loops, fading in over two seconds
}

void forest_scene::storm_over() {
    m_rain.stop(3s);
}
```

:::caution[A fade-out calls the finish callbacks]

A `stop()` or a `pause()` given a fade time calls the owner's `on_finished` when the fade ends, as
a sound that ends by itself does, and `pause_music()` given one calls `on_music_finished`. Only a
stop or a pause without a fade, `stop_music()` and a replaced track call nothing. Where such a
callback is set, pause and stop without a fade, or clear the callback first: a pause menu that
paused the jukebox's music with a fade would make it play its next track. An effect's `stop()`
given a fade time does the same, once for each of its channels.

:::

## Volume

Every sound plays at **master × group × its own**. The master volume is the device's gain and
reaches everything. The groups are the effects and the music: `set_sfx_volume` reaches every
effect at once, and `set_music_volume` the slot and every `music_stream`. A sound's own factor is
its `play()` volume, or its stream's `set_volume`. The setters clamp to 0 to 1, and
`get_master_volume`, `get_sfx_volume` and `get_music_volume` give the values kept. The three are the
sliders of a settings menu; a game applies the player's choice in `ready()`, where [the player's
files](./player-files.md) can be read:

```cpp
void my_game::ready() {
    const volume_settings v = read_volume_settings();   // the game's own, from its settings file
    neutrino::set_master_volume(v.master);
    neutrino::set_music_volume(v.music);
    neutrino::set_sfx_volume(v.effects);
}
```

The PC speaker plays at the effects volume as it is when its `play()` is called; a later change
reaches it at its next `play()`.

## The PC speaker

The IBM PC's built-in speaker sounded one square wave at a time, at one loudness, at a frequency
the program set; DOS games beeped, buzzed and played their tunes on it. `pc_speaker` plays the same:
one square wave at one loudness, tone after tone. It plays no samples.

`create_pc_speaker()` makes one. The speaker keeps a **queue** of tones and silences:

| Call | Queues |
|---|---|
| `sound(hz, duration)` | a tone; 0 Hz or less is a silence, and above 20 kHz is 20 kHz |
| `silence(duration)` | a silence |
| `beep(hz)` | a tone of 100 ms, 1000 Hz unless given |

A duration of zero or less queues nothing. `play()` starts the speaker. A playing speaker plays its
queue in order, and silence while the queue is empty: it goes on playing, so a tone queued later
sounds as soon as the ones before it have. A game starts its speaker once and feeds it, as a DOS
game fed the real one: Turbo C's `sound(440); delay(200); nosound();` is
`speaker.sound(440.0f, 200ms);`, queued without waiting.

`queue_size()` counts the tones and silences not yet started, and `is_queue_empty()` says whether
there are none. `clear_queue()` drops them, and the tone that sounds plays out. `stop()` cuts the
tone that sounds and keeps the queue for the next `play()`; to silence the speaker at once and
forget the rest, call both.

`pause()` silences the speaker for good: the speaker has no `resume()`, and neither `play()` nor
`stop()` undoes a pause. To hush it for a while, `stop()` it and `play()` it again.

### Tunes in MML

`play_mml(text)` plays a tune written in MML, the Music Macro Language of BASIC's `PLAY`
statement: it replaces the queue with the tune's tones and starts the speaker. A tune starts at
octave 4, with quarter notes, at tempo 120.

| Command | Means |
|---|---|
| `C` `D` `E` `F` `G` `A` `B` | a note; `#` or `+` after it is sharp, `-` flat; then a length (4 is a quarter note, 8 an eighth) and a `.` that makes it half as long again |
| `R` or `P` | a rest, with a length as a note has |
| `O0` to `O6`, `<`, `>` | the octave; one down; one up |
| `T32` to `T255` | the tempo, in quarter notes a minute |
| `L1` to `L64` | the length of the notes that give none |
| `MN`, `ML`, `MS` | normal (7/8 of each note sounds), legato (all of it), staccato (3/4) |
| `V0` to `V15` | read and ignored: the speaker has one loudness |
| `MF`, `MB` | read and ignored: the game never waits for the speaker |

A character that is no command is skipped; `play_mml(text, true)`, the strict form, fails on it
instead, though both skip an `M` followed by no mode above. An octave, tempo or volume out of its
range is clamped to it; an `L` outside 1 to 64 becomes `L4`. `play_mml` returns false when it cannot read
the tune, and the queue is then empty. It starts a stopped speaker without taking the effects
volume, so a game starts the speaker with `play()` first:

```cpp
using namespace std::chrono_literals;

class title_scene : public neutrino::base_scene {
  public:
    void on_enter() override {
        m_speaker = neutrino::create_pc_speaker();
        m_speaker.play();                              // on from here, silent while nothing is queued
        m_speaker.play_mml("T160 O4 L8 C E G >C4 <G4 C2");
    }

    void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
        if (in.pressed(neutrino::key::space)) {
            m_speaker.stop();                          // cut the tune off
            m_speaker.clear_queue();                   // and drop the rest of it
            for (float hz = 200.0f; hz < 2000.0f; hz *= 1.2f) {
                m_speaker.sound(hz, 15ms);             // a rising sweep
            }
            m_speaker.play();
        }
    }

    void render() override {}

  private:
    neutrino::pc_speaker m_speaker;
};
```

## Formats and codecs

A sound is read by what its bytes are, not by its file name: each codec looks at the start of the
data, and the first that recognises it reads it. The engine has these:

| Kind | Formats |
|---|---|
| Sampled sound | WAV, MP3, FLAC, Ogg Vorbis, AIFF, VOC (Sound Blaster), 8SVX (Amiga) |
| Tracker modules | MOD, S3M, XM, IT and the other formats libmodplug reads |
| Music as notes, played on an emulated OPL FM chip | MIDI, MUS (Doom), XMI, HMI, HMP, CMF |
| Sound-chip logs | VGM, OPB |
| Notation | MML text |

Each format is an option of musac's build, on unless turned off: `NEUTRINO_MUSAC_CODEC_ALL` sets
the default for all of them, and `NEUTRINO_MUSAC_CODEC_` with `DRWAV`, `DRMP3`, `DRFLAC`,
`VORBIS`, `AIFF`, `8SVX`, `MODPLUG`, `VOC`, `SEQ` (the MIDI family), `CMF`, `OPB`, `VGM` or `MML`
sets one. A format turned off is not in the program at all.

### A game's own format

A format the engine does not know, such as a DOS game's own sound bank, is read by a codec the game
writes: a class derived from `musac::decoder` (`<musac/sdk/decoder.hh>`), and a function that says
whether a stream holds the format. The game registers the two:

```cpp
#include <musac/sdk/decoder.hh>

class snd_decoder : public musac::decoder {
  public:
    static bool accept(musac::io_stream* in);       // are these bytes ours?

    const char* get_name() const override;
    void open(musac::io_stream* in) override;        // reads the header; throws on a bad one
    musac::channels_t get_channels() const override;
    musac::sample_rate_t get_rate() const override;
    bool rewind() override;
    std::chrono::microseconds duration() const override;
    bool seek_to_time(std::chrono::microseconds pos) override;

  protected:
    // Fills buf with up to len samples in -1 to 1, the channels interleaved; call_again
    // while more follow.
    std::size_t do_decode(float* buf, std::size_t len, bool& call_again) override;
};

void my_game::ready() {
    neutrino::register_decoder_once("my_game.snd", snd_decoder::accept,
                                    [] { return std::make_unique <snd_decoder>(); }, 100);
}
```

- **Detection.** The function is given the stream at the sound's start and may read as far as it
  needs: the stream is set back before the next codec looks, and before the chosen one opens it.
  One that throws counts as a no.
- **Priority.** The codecs are asked highest priority first; the engine's own use 10 (MML) to
  100 (WAV).
- **Once.** `register_decoder_once(id, ...)` registers the first time it is given an id, and does
  nothing after; it returns whether it registered. The id is the game's own name for the codec,
  which the engine only compares. So the call can sit beside the code that needs the codec, even
  where that code runs on every level. `register_decoder(...)` adds the codec on every call, and a
  codec cannot be removed, so called per level it piles up copies that every later sound is checked
  against.
- **Per run.** The codecs belong to the run: each run of the application starts with the engine's
  own, and forgets the ids with them. A game registers its own in every run, in `ready()` or
  later. Registering throws when no application runs, and `register_decoder_once` throws for an
  empty id.
- **Thread.** A codec may decode on the audio thread, while its sound plays, so it touches nothing
  but its own stream.

## Threads and timing

Every call is made on the main thread, as the rest of the engine's are. The sounds are mixed on
SDL's audio thread, on the device's clock, and the simulation does not pace them: fixed steps, a
scene paused by `pauses_below`, a game that slows its simulation down, none of them reach the
sounds. A game that pauses pauses its sounds itself:

```cpp
using namespace std::chrono_literals;

class pause_scene : public neutrino::base_scene {
  public:
    neutrino::scene_flags flags() const override { return neutrino::scene_flags::pauses_below; }

    void on_enter() override { neutrino::pause_music(); }      // at once: a faded pause calls on_music_finished
    void on_exit() override { neutrino::resume_music(300ms); }

    void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
        if (in.pressed(neutrino::key::escape)) {
            neutrino::pop_scene();
        }
    }

    void render() override {}
};
```

Fade times are `std::chrono::microseconds` of real time, and zero unless given: the change is made
at once. `300ms` and `2s` convert to them.

The finish and loop callbacks run on the main thread. The audio thread only counts that a sound
ended or looped: it may not wait for a lock or allocate, and the game's state is the main
thread's. At the start of each frame, before the input is read and before the fixed steps, the
application calls the callbacks, once for each count. So a callback may change the game's state
and start sounds, and the frame's steps see what it did; it runs up to a frame after the sound
ended. A callback that throws ends the application, as a scene that throws does. In a Simplex
program the callbacks run before `on_update`.

## Errors

The loaders and an effect's `play()` throw `std::runtime_error`:

| Call | Throws when |
|---|---|
| `load_sfx(path)` | the file cannot be opened |
| `load_sfx(stream)` | nothing can be read from the stream |
| `sound_effect::play()` | no codec recognises the sound, or the one that does cannot open it: an effect's format is first looked at when it plays |
| `load_music(path)`, `play_music(path)` | the file cannot be opened, or no codec reads it, or the one that does cannot open it |
| `load_music(stream)`, `play_music(stream)` | nothing can be read from the stream, or no codec reads it, or the one that does cannot open it |
| `register_decoder`, `register_decoder_once` | no application runs; for `register_decoder_once`, an empty id |

While audio is inactive, and when no application runs, only the reading is checked: the path forms of `load_sfx` and `load_music`
still check that the file opens, the stream forms still read the stream, and `play_music(path)`
checks nothing. The PC
speaker never throws, and `play_mml` returns false for a tune it cannot read. A missing device is
not an error: [audio lives with the application](#audio-lives-with-the-application).

A throw from a scene's call ends the application ([Scenes](./scenes.md#a-scene-that-throws-ends-the-application)).
A game that plays on without a sound it cannot load catches the exception and keeps an inert owner.
For an effect that catches a missing or empty file; a format that no codec reads throws later, at
the effect's first `play()`:

```cpp
neutrino::sound_effect load_optional_sfx(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    try {
        return neutrino::load_sfx(in);
    } catch (const std::runtime_error&) {
        return {};                              // inert: plays nothing
    }
}
```

## Next

- [The player's files](./player-files.md) — where the player's volume settings are kept.
- [The game's files](./game-files.md) — finding the sounds the game ships.
