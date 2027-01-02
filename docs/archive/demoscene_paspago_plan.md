# What the demoscene gallery can take from the PasPaGo archives

A survey of the graphics page of Paschalis Pagonidis' Pascal site
(https://paspago.fortunecity.ws/graph.htm), done 2026-12-30, and a plan of what to borrow.
66 links: 64 archives and documents downloaded, two (psp22, Vid101) gone from the site. The 63
archives were unpacked and their sources and texts read; nothing was built or run. The
archives are kept in `~/games/paspago/` (`graph/`, `anim/`, `tut/`, `docs/`, as the site sorts
them), beside `~/games/bas/`; the survey reports, the font report and the glyph sheets in
`~/games/paspago/notes/`.

Status: **done.** Every port of §7 is done, the last on 2027-01-01, and the fonts of §5 ship
as onyx_font built-ins since 2027-01-02.

Decided by the user, 2026-12-30, as the unification plan was finished:
- **§1, GFXFX2: left as it is.** The notice and the 25 ports stay unchanged.
- **§5, 1, xlib: the decoder and the fonts.** An XLIB font decoder in onyx_font, and the nine
  files embedded unmodified as built-ins, with credit.
- **§5, 2, SLIDE's font: used, credited,** in the gallery only, so STARWAR2's frames stay exact.
- **§7: the S ports of §3 first.**
- **Group D: ported, last** (§7, 7), treated as the 25 GFXFX2 ports already in the gallery.
- **The reference tooling stays in scratch:** the BP7 builds in DOSBox and the emulated PC
  that records a program's frames at each retrace are rebuilt in a session's scratch area when
  a port needs them.

## 1. The gallery's own GFXFX2 licence: a question for the owner

`THIRD_PARTY_NOTICES.md` calls Bas van Gaalen's GFXFX2 routines public domain. The files say
something narrower:

- `/home/igor/games/bas/` mixes two releases. The 1994 one (`READ.ME`, 1994-06-22: "As you might
  have guessed: this is all public domain") has a "Holland, PD" line in most sources. The 1995
  one, GFXFX2 proper (`GFXFX2.DOC`, 1995-02-14, the same file as PasPaGo's), says "Remember: this
  is shareware!", asks US$10 or Hfl.20 to register, and grants nothing about changing or
  redistributing the sources.
- Of the 85 Bas programs the gallery's cards cite, 37 carry a "PD" line. 14 more belong to the
  1994 release: 12 dated 1994-06-22 (the day of the PD `READ.ME`), STRETCH (1994-05-10), and
  STARS2, which GFXFX2 renamed STARS. The other 34 are the 1995 shareware files.
- 25 of the 34 are translated by ports: 3D_13H, 3D_FCUBE, 3D_STARS, 3D_TMAP2, 3D_TMAP3, BOUNCE,
  DOTS3, PALTEST, PLASMA1, PLASMAT, SCALE, the eleven SCR_* scrollers, SPRITES1-3, WORMHOL1 and
  XFADE. The other 9 (3D_HOLE, 3D_TRANS, DOTS1, DOTS2, LENS, PIXELATE, ROTATE1, VOXEL, WAVY) are
  cited only by the gallery's own effects, which reconstruct the idea rather than translate the
  code.

So the notice is right for the 1994 files and unsupported for the 25 ports. Ways out, the first
recommended:

1. **Correct the notice now** to say what the files say (the 1994 release public domain, the
   1995 programs shareware), and **ask Bas van Gaalen** for a statement covering GFXFX2. He
   thanks Alexander Chalfin and others by name in `GFXFX2.DOC`, and sceners of the period are
   often still reachable.
2. Look for a later release or a SWAG copy of the 35 that carries a PD line.
3. If neither works, the 25 ports would need the clean-room route of §2: the gallery's own
   effects after the same ideas, without the exact frames.

Not legal advice. This plan changes nothing about it; the owner decides.

Decided 2026-12-30: left as it is. The notice and the 25 ports stay unchanged, and the group D
variants of §3 are ported last, as those 25 are.

## 2. How each archive may be used

Copyright covers a program's code and data (sources, tables, palettes, pictures, fonts), not its
idea or algorithm. Each archive falls in one of four groups:

| Group | What the files say | Route |
|---|---|---|
| A | Permission: public domain, "free to do whatever you want", "may be used freely", "use it in your code, but please credit" | **Port**: frames exact, the original named and credited |
| B | No terms at all. That is not permission: the author keeps every right | **Clean room**, or skip |
| C | Terms that forbid it: "all rights reserved", "may not modify … then redistribute", "ripping any code off is not allowed" | **Clean room**, or ask the author |
| D | GFXFX2's 1995 shareware files | Follows §1 |

**The clean-room route.** An agent that read the original writes a behaviour spec in prose:
what is on screen, the maths as formulas, the timing, the palette's character. It contains no
code, no tables and no copied figures. I review the spec for leaked expression. A fresh agent
that never saw the archive implements it as one of the gallery's own effects. The effect then
has its own palettes and figures and says "after an idea in X". Its frames are not the
original's, so U5's rule for own effects applies, not the ports' rule.

**Generic techniques skip the spec.** A Qix, a spread fire or a feedback zoom is common
knowledge, so the gallery writes its own directly and cites no one's code.

**Clean rooms only where they add a look.** Where the gallery already has its own effect of the
technique (bump on card 24, rotozoom on 25, voxel on 2 and 43), a clean-room copy of a group B
program adds nothing, and the candidate is dropped.

## 3. Ports (group A)

Each is a variant on an existing card unless marked new. A card that holds one file today
becomes an `effects/<card>/` card first (S).

| # | Program | Licence (file: words) | Goes to | What it adds | Effort, blockers |
|---|---|---|---|---|---|
| 1 | trnsvect `TRNSVECT.PAS`, David Dahl 1994 | TRNSVECT.PAS: "This program is PUBLIC DOMAIN" | card 15, its first port | Red, green and blue squares OR-ed as glass over a palette-scrolled checker | S. Real48 rotations; the 26-entry tint rings that slip against the 25-entry checker |
| 2 | tf_texmp `TEXTURE.PAS`, Stefan Ohrhallinger 1993 | TEXTURE.DOC: "Feel free to use this in your productions - Feel free to credit me" | card 25, its first port | Rotozoom of a real picture (the AARDVARK mascot), zoom growing with the angle | S. The packed 32-bit add whose carry spills; KEWLAARD.SPR/.PAL converted once to an embedded picture |
| 3 | burn `BURN.PAS`, Frank Jan Sorensen, Joachim Fenkes, Stefan Goehler | BURN.PAS: "use it in your code, but please credit"; all three ask for credit | card 8 | A spread (Doom-style) fire you light with Space and water with W; every fire on card 8 averages | S. The asm's pixel order and edge columns |
| 4 | danpwsrc `ORANGE/LABER.PAS`, Daniel Vollmer 1996 | README.TXT: "please credit/greet me" ("cardware"); after Paul H. Kahler's rotozoomer | card 25 | XOR texture rebuilt an eighth a frame (smears), two counter-rotating layers dithered together | S. Credit Kahler too |
| 5 | bas `MODEX.PAS` (1994) | MODEX.PAS: "by Bas van Gaalen, Holland, PD" | card 34 | Two x²±y² zone plates sliding against a moving split screen | M. Start address and line compare on `unchained_80x400`'s memory |
| 6 | demostuf `RUBBER2.PAS`, Bjarke Viksoe 1994 | RUBBER2.PAS: "YOU ARE FREE TO DO WHATEVER YOU WANT WITH THIS PIECE OF CODE" | **new card** "Rubber Vector" | A lit cube whose window row y ≥ 1 comes from the frame drawn 101 - y passes before, row 0 from this pass's: a jelly cube | M. Mode X page flipping only, which a plain frame shows the same |
| 7 | danpwsrc `BALL/BALL.PAS`, Vollmer | README.TXT, as 4 | **new card** "Dragonball" | Kefrens' 1024 spikes through a translucent disc | M. `randomize` gets the gallery's fixed seed |
| 8 | danpwsrc `HIGHCOL/HICOL2.PAS`, Vollmer | README.TXT, as 4 | card 34 | Three ring patterns on red, green and blue scanlines mixing into colour | S–M. `unchained_80x400` exists |
| 9 | danpwsrc `ADVISORY/ADVISORY.ASM`, Vollmer | ADVISORY.ASM: "Credit me if you use something!" | card 5 | The only text-mode plasma: 80x100 out of half-block characters | S–M. Its two text lines advertise a warez BBS with a phone number: replaced by a neutral line, the one deviation, recorded on the card |
| 10 | demostuf `STARWAR2.PAS`, Viksoe | as 6; the font: README.TXT "Font by SLIDE", no terms | **new card** "Star Wars Scroller" | A text crawl on a perspective plane | M. SLIDE's font (§5) |
| 11 | ml_vectb `VECTBALL.PAS`, Maple Leaf (Gruian Radu) 1996-97 | !READ.ME!: "This code is freeware … No rights reserved", credit asked | card 21, its first port | 48 balls morphing through eight shapes, then a fountain; all its data shipped | L. `XImagePut` exists only in XMODE.OBJ (Kaos' library): its behaviour is read from a disassembly, not copied |
| 12 | danpwsrc `TEX`, `TEX3`, `TEX/3D`, Vollmer | TEX/COMMENT.TXT: "don't just rip and say it's your own" | card 27 | Environment and texture mapping with a Z-buffer on a torus; a wobbling and a red/blue anaglyph version | L. His engine in `geometry/vollmer_object`, `raster/vollmer_spans` and `pictures/vollmer_maps`, his `.666` models embedded as they are |
| 13 | X-Sharp 21 `DEMO1`, Michael Abrash 1992 | README: "This material may be used freely; it is provided free of charge" | card 49 | A faceted ball under three coloured spotlights, some faces bear-textured | M–L. Needs a VGA 320x240 display |

Not taken although allowed: FOM4 (FOM4.PAS: "for internal use only"), demostuf's BIGROT,
ZLOGO, BOX1, MAGNIFY, FLAME1, PLASMA2 and STARS1, which repeat cards 25, 54, 42, 7, 8, 5 and 6.
demostu3's Gouraud face is blocked by the unknown origin of its `.3DS` models.

From GFXFX2's 1995 files (group D), ported last (decided 2026-12-30): STRETCH as a variant on card 40 (S),
COPPER4 as a variant on card 9 (S–M), COPPER3 as a third program on `color_mix_copper.cc` (S),
STARS as card 32's first port (S) and PLASMA2's palette as a key on PLASMA3 (S).

## 4. The gallery's own effects after group B and C ideas

| # | Idea, from | Route | Goes to | Effort |
|---|---|---|---|---|
| 1 | Palette-cycling line art: a figure drawn once, then the palette turns (cygraph's Cyest "Mathematical Art", 1svga's rosettes) | clean room, the gallery's own figures | **new card** "Line Art" | M |
| 2 | Polar fractal plasma grown ring by ring, then palette shows (cplasma) | clean room | **new card** "Fractal Plasma" | M |
| 3 | A logo stamped into a feedback zoom with a jittered blur (Chalfin's zoom) | generic, written directly | card 52 | S |
| 4 | A tunnel textured with a fractal plasma, its lower half mirrored (plasma_tunnel) | generic, written directly | card 26 | S–M |
| 5 | Qix: two bouncing end points with a fading trail (pix2's demo) | generic, written directly | card 35 | S |
| 6 | Snow that piles up on what is drawn (Secret's `snow.txt`, a description with no code) | written from the description | **new card** "Snow" | S |

Dropped: Chalfin's bump, land, voxtut, rot and Semper-Fi, fract, the VLA starfield, tpfire,
Burn 2.0 and krush16. The gallery has its own effect of each technique (cards 24, 2, 25, 43,
6, 8), and Burn (§3, 3) ports the spread fire with permission. Their authors can still be asked.
A port with permission would be each card's first port.

## 5. Fonts

onyx_font reads raw 8xN dumps, BGI, Windows, GEM and 27 game formats today.

| # | Fonts | Format | Licence | Plan |
|---|---|---|---|---|
| 1 | xlib's nine: TINY4 (4 px), SMALTHIN (6), FIXED6X8, VAR6X8 (8), CRISP6X9, VARSWISL, VARSWISB (9), MODERNB (10), TIMPANI (11) | XLIB user font: a 4-byte header, then per glyph its rows and a width byte, bit 0 leftmost; FIXED6X8 reads with `load_raw` today | XLIB.DOC: "placed in the public domain", every module "in the public domain"; but its title box: "I informally reserve all rights to the code in XLIB", and it asks that no modified versions be distributed | **Recommended**: an XLIB decoder in onyx_font (S), the files embedded unmodified as built-ins with credit, once the owner accepts the title box's line. Small hand-tuned proportional HUD and UI fonts, unlike the IBM faces onyx ships |
| 2 | SLIDE's display font in demostuf `FONT.LBM`: 48 glyphs of 24x32 in 7 colours, a shaded "drip" face | a picture plus a cell map, not a font format: onyx_image reads the LBM | README.TXT: "Font by SLIDE", no terms; Viksoe's permission covers his code | The gallery only, for STARWAR2 (§3, 10), with credit, if the owner accepts. Otherwise STARWAR2 uses another font and its frames are not exact |
| 3 | 1svga's 16x16 and 24x24 faces: blackletter (1616GTH#), script (1616HND), 1616CUT, 1616BLD#, 2424ROUD | headerless, size in the file name, MSB first; `load_raw` reads the fixed ones, the `#` ones are proportional (S) | CHEN: "Don't modify my programs and data !", no commercial use | Blocked: needs Jou-Nan Chen's permission |
| 4 | The classic DOS 8x14/8x16 styles: 64 in cygraph's CYGRAPH.CSL, 24 in grafx14's CHS files (Frankfurt, Future, LCD, Script, Hollow, Broadway, Medieval, Cyrillic, Greek, Hebrew, Thai, Gaelic) | raw 8xN after a small header: `load_raw` reads them | "All right reserved" (cygraph), "Ripping any code off is not allowed" (GrafX); neither drew them (Dragon is the same in both), so their origin is unknown | Blocked until the original collection and its terms are found |
| 5 | grafx14 HYENA (antialiased marker lettering) and LITTN2 (an octagonal stroke font), spx30's SFN fonts, pix2's SMALL | GrafX's CHS (M), SFN (S), pix2's (S) | GrafX needs Goehler's permission; SPX shareware; pix2: "Distributing any parts of the kernel alone is illegal" | Blocked |

Not worth adding: bgi256 FNTIMG, grafx14 SYS8X16 and SYSFONT2, gx2a3 SYSFONT and cygraph's
Font8X8/8X14/8X16 are IBM's faces or near copies; 1svga `SCRI.CHR` is Borland's script font,
which onyx reads; gfxfx2 `CHARS.INC` is card 48's font already.

Bitmap typefaces are treated differently by country. In the US a typeface design is not
protected, and plain bitmap fonts usually go with it. Elsewhere, Germany and the UK among them,
designs can be. The table therefore follows each file's own terms.

### 5.1 The other collections: decided 2027-01-02

The owner decided on 2027-01-02 that rows 3 to 5 ship after all. Their files are still under
copyright, but a bitmap typeface design is unprotected in the US, and its 25 years in the UK and
Germany have passed. Decided with it:
- **All of them ship**, credited, as onyx_font built-ins: Chen's 34, Cyest Graph's 64, GrafX's 22
  bitmap fonts with HYENA and LITTN2, SPX's 7 and Pix2's SMALL, each file byte for byte.
- **Copies of IBM's BIOS fonts are left out**: Cyest Graph's Font8X8, Font8X14 and Font8X16 and
  GrafX's SYS8X16, SYS16X16 and SYSFONT2. That leaves Cyest Graph 61 fonts.
- **onyx_font gives each collection one enum and one lookup**, `grafx_font(grafx_face::dragon)`
  with its file beside it; XLIB's nine take that shape too, as neutrino is their only user. The
  BIOS fonts keep their three functions. neutrino names each collection as it names XLIB's: an
  enum and `font::create` of it.
- **neutrino draws every font as a tinted mask.** HYENA's pixels are grey levels, so it draws
  antialiased, as a TrueType font does; the SPX fonts' colours are not drawn, only their shapes.
- **Chen's values are named by style and size**, his abbreviations written out
  (`gothic_16x16`), as his file names start with digits.

How each library drew its text, checked in DOSBox against the compiled units or read in the
sources, so that each font spaces as its program spaced it:
- **Chen** (SVGA256.TPU, checked on all 34 files): a fixed font moves the pen by its nominal width
  (9 for the 0916 fonts, whose rows are 8 bits) and draws every bit of its rows. A `#` font moves
  by its ink's rightmost column plus 2, a blank glyph by half its byte-rounded width. The 36-glyph
  files are 0 to 9 and A to Z. 1616CHN's 45 hanzi, Chen's name 陳洲男 among them, keep the codes
  FONTS.PAS gives them, 97 on: two of them are not read with certainty, and 40 to 44 repeat five
  of the others smaller, so they could not all have code points of their own.
- **SPX** (SPX_SFN.TPU, checked on all 7 fonts): a glyph moves the pen by its ink's rightmost
  column plus 2, a blank one by its width plus 1; a space it has no glyph for by half its widest
  glyph, rounded up, and any other missing code by nothing.
- **Cyest Graph** (CYGRAPH.PAS `outtextxy`): the pen moves by the font's width plus a separator
  the caller chooses; each row draws its width plus one bits, from the top bit.
- **GrafX** (GRAFX.PAS `writexy`): a bitmap font moves by its width plus the header's distance;
  HYENA draws each sprite at its own offsets and moves by its stored width plus the distance, and
  by the header's width for a code it lacks; LITTN2 moves by its widest point plus a twelfth of
  its size, a space by its size squared over 7. The demo's palette for its closing text in HYENA
  gives index 32 + i the grey 2i of 63, i from 0 to 31: that is its coverage. (A line left
  commented out gives 31 + i the value 2i - 1, i from 1, which GrafX 1.4's 8-bit `setrgbpalette`
  would draw nearly black.)
- **Pix2** (PIX2TEXT.PAS `PixWrite`): the pen moves by each glyph's width plus 1.

Order: XLIB's reshape; Chen; Cyest Graph; GrafX's decoder and fonts; SPX's decoder and fonts;
Pix2's; then neutrino's names for them.

## 6. Picture and animation formats

- onyx_image and onyx_anim already read everything these archives use: PCX, LBM, BMP, GIF,
  CEL, FLI and FLC, and Deluxe Paint ANM.
- tf_texmp's SPR (a 4-byte size, then raw pixels) and its PAL are embedded as they are and read
  by `pictures/kewlaard_picture`, as EXPLORER.INC is read as it is (decided 2026-12-31, in place of
  a conversion). The picture is signed "SaNa"; TEXTURE.DOC's words are the archive's only terms,
  so the notice says that and credits the signature (decided 2026-12-31).
- spx30's `GUNHERO.CEL` is an Animator Pro CEL, which is an FLC. onyx_anim reads it by content
  but does not list `.cel`: worth one line and a test with a file of its own, not SPX's
  (shareware).
- demostu3's DLPLAY documents the DL animation format. It could become an onyx_anim decoder,
  written from the format, if DL files are ever wanted.

## 7. Order

The unification plan is done (2026-12-30), and §1 and §5's questions are decided.

1. ~~§1, the owner's decision on GFXFX2.~~ Left as it is.
2. The S ports of §3: trnsvect, tf_texmp, burn, LABER, then HICOL2 and ADVISORY. Each card
   that holds one file becomes a directory first. trnsvect is done (2026-12-30): card 15 is
   `effects/glass/`, Dahl's line rule is `dahl_line_pixels` in `raster/lines.hh`, and the port
   matches all 391 frames of the reference run in double precision, so no Real48 is needed.
   tf_texmp is done (2026-12-31): card 25 is `effects/rotozoom/`, the port matches all 792
   frames of its reference run (its cycle is 720), the screen size it asks for typed as keys.
   burn is done (2026-12-31): card 8's sixth fire, matching all 1480 passes of a run with each of
   its keys pressed, and a second run of many matches and the intensity's limits; its Space is M
   (the card's Space), its help screen is skipped, and `random_generator` gained the seed step and
   Random's Real form, pinned to BP7's numbers.
   LABER is done (2026-12-31): card 25's second program, matching a full cycle of 1024 passes in
   two planes and 297 in one. It asked for one plane or two; it starts with two, and 1 and 2 start
   it again (decided 2026-12-31). Its retrace wait read 3D4h, the CRTC's index, for the input
   status; the index the mode set leaves has bit 3 on, so it never waited.
   HICOL2 is done (2026-12-31): card 34 is `effects/moire/`, the own moiré's mode moved to M, and
   the port matches all 1090 passes of its reference run on `unchained_80x400`, and passes 6493 to
   6692 of a longer one, across the pass where its 16-bit counter times ten wraps.
   ADVISORY is done (2026-12-31): card 5's eighth plasma, on `text_mode_canvas`, matching all 443
   retraces after its intro, and its starfield after End at each of four retraces in a row. Its BBS
   lines were written through DOS, which keeps the attribute, so they were black on black: the port
   leaves them out and needs no neutral line. Its intro is skipped (decided 2026-12-31).
3. The M ports: MODEX, RUBBER2, BALL, then STARWAR2 once §5, 2 is decided.
   MODEX is done (2026-12-31): card 34's first program, on `unchained_320x800`, a new display of
   each pixel its own and 800 rows; the screen gained `set_start_address` and
   `set_line_compare`, named and bounded as the text mode canvas's. The port matches all 287
   passes of its reference run; the reference tool gained the VGA's planes for it. RUBBER2 needs
   1.6 MB and BP7's protected mode, which the reference tool does not run, so it goes after
   BALL and STARWAR2 (decided 2026-12-31).
   BALL is done (2026-12-31): new card 59, Dragonball, matching all 899 passes of its reference run,
   keys included; its Bresenham's rule on 16-bit offsets walks `zingl_line_pixels`' pixels on lines
   shorter than 16384 pixels, so it adds no rule. A key held counts once, as on every card: the
   BIOS's key repeat is modelled nowhere (decided 2026-12-31). Its reference charges the program's
   copy to the screen most of a frame, as its retrace returns at once inside a retrace and the
   emulator moves the beam only as the program reads the VGA's status. STARWAR2 takes card 60 and
   RUBBER2 card 61 (decided 2026-12-31).
   STARWAR2 is done (2026-12-31): new card 60, Star Wars Scroller, matching all 398 passes of its
   reference run, a pass a retrace. The reference is the program without its timer, waiting for each
   retrace itself, as the reference tool runs no timer interrupts. The timer's seven ticks of 2.19
   ms come before the next retrace, as setting it again at a retrace ticks at once; the program and
   RUBBER2, each made to count its passes, ran 1,400 in 20 s in DOSBox. A first reading that the
   timer missed every other retrace was wrong and fixed. SLIDE's FONT.LBM is embedded as it is and
   read by `pictures/slide_font`. The odd last pixel of a plane its word copies left out always
   shows a blank column of the text, so the port draws every pixel.
   RUBBER2 is done (2026-12-31): new card 61, Rubber Vector. Its reference is the program built
   for real mode, each of its 101 frames of 16001 bytes kept in an EMS page and mapped before the
   program touches it, and its timer's wait made a wait for the VGA's retrace; its drawing is
   unchanged (decided 2026-12-31). The reference tool gained EMS for it. The port matches all
   327 passes of one run and passes 929 to 1127 of another, across the turn's repeat at 1024.
4. The onyx_font XLIB decoder and fonts, once §5, 1 is decided.
   Done: the decoder and the nine fonts in onyx_font (2026-12-31), the fonts byte for byte with
   their credit and read as XLIB's XCharPut draws them, so FIXED6X8's ⌂ keeps the seventh column
   of ink it puts in the next character's cell. neutrino makes them with `font::create(xlib_font)`
   (2027-01-02). No ported program draws with them.
5. §4's own effects: Qix, the feedback zoom, Snow and the plasma tunnel directly. Line Art and
   Fractal Plasma through the clean room.
   Done (2026-12-31), decided along the way: card 35 becomes a directory, linedance3.cpp then
   the Qix, and linedance3.cpp's symmetry key moves from Space, now the card's, to M; card 52
   likewise, chaoszm then the feedback zoom, chaoszm's palette key to P; the plasma tunnel is card
   26's third tunnel, its plasma grown by `fill_fractal`, the diamond-square steps moved out of
   card 43 into `gallery/surfaces` (card 43's frames checked the same before and after); Snow,
   Line Art and Fractal Plasma are new cards 62, 63 and 64. The own effects' frames are not pinned,
   as the gallery's rule for own effects says; the variant cards' texts are tested, and
   `fill_fractal` in `tests/lib`. The clean-room specs were reviewed for leaked expression before
   fresh agents wrote the two effects; Line Art's first fan, rosette, ribbon and webs drew so many
   lines that they showed as solid gradients, and were thinned after a look at their frames.
6. The L ports: ml_vectb, the TEX family, X-Sharp DEMO1 with its 320x240 display.
   VECTBALL is done (2026-12-31): card 21 becomes a directory, VECTBALL then the gallery's own
   vectorballs, whose shape key moves from Space, now the card's, to M; the own effect's credit to
   BOPS.PAS, which it never ported, is dropped. The port matches all 4588 frames of its reference
   run, both parts, the fades and the end, 340 frames of a second run with Enter pressed in part one
   and during the fade, and 458 of a third with it pressed once. Its tables are worked out in Turbo
   Pascal's software Reals: the runtime gained their sum, product, quotient, sine and cosine, ported
   from the System unit and checked against BP7's own results for 8152 pairs, as doubles miss six of
   the program's table entries, among them the fountain's top, 99 where a double makes 100. Decided
   along the way: the logo is shown, as Maple Leaf's signature, where the program asked; its timer's
   work is done each retrace, as STARWAR2's; its Randomize reads 12:00:00.00; the fades' steps,
   which change mid-frame, show here as the frame's first scanline showed them, the one way the port
   differs from a VGA; after the last fade it starts again instead of writing its credits in text
   mode, dropping the keys left; the forms' files, _INIT.BAL and the like, are embedded as
   ML_INIT.BAL and so on, as C++ reserves the names their leading underscore makes; the green ball,
   loaded and never shown, is left out.
   TEX is done (2026-12-31): card 27 becomes `effects/environment_map/`, renamed Environment-Mapped
   3D Objects, TEX then the gallery's own chrome polyhedra, `environcube_effect.cc` moved to
   `chrome_polyhedra.cc`, its shape key moved from Space, now the card's, to M. The own program
   goes second, though it was the card's first, as on cards 21, 35 and 52: it is the gallery's
   own, after Gardhage's `environcube.cpp`, not a port, so the card's port leads and its credits
   list TEX only. The port matches every pass of its reference runs, answered at the start as each
   object: 593 with BOINGTOR, 523 with each of the cube, CUBOID, TOR4, VDOPC, X and Y, and 1182
   with FACE, each a whole cycle of 512; the shipped TEX.EXE gives the same 593. The engine goes
   where TEX3 and 3D/TEX will share it: CALC.ASM's fixed point in `geometry/fixed_math` (BALL's
   too, its frames the same), the objects, their normals and TransPunkte in
   `geometry/vollmer_object`, EnvLine and ShadedXLines in `raster/vollmer_spans`. Its sine,
   cosine and shade tables, worked out in software Reals, match BP7's own entry for entry; the
   runtime needed nothing new. Decided along the way: it starts as after Return, N and N, with
   BOINGTOR, and O takes the next object, the cube its C answer made and then the other files in
   name order, starting it again; Double and Two Colours get no keys, as neither changes anything
   in it; a pass takes a retrace, it runs until the card is left, and its frame rate at the end
   is left out; its seven objects, texture and environment map are embedded as they are, under
   their own names. Its texture loop copies its last rows past the segment's end, round to its
   start; the port does so too, and its first frames differed in 70 pixels until it did. X and Y
   each draw three pixels a cycle from the environment's segment past the file, which the program
   never sets; the port reads 0 there and matches the reference.
   TEX3 and 3D/TEX are done (2026-12-31): card 27 shows TEX, TEX3, 3D/TEX, then the gallery's
   own chrome polyhedra. What the three share moved out of `textured_objects.cc`: the sine and
   cosine tables to `vollmer_angle` and SetMatrix to `vollmer_turn` in `geometry/vollmer_object`,
   beside TEX3's wobble, `wobble_vollmer_object`; Read4096 and the environment map's read to
   `pictures/vollmer_maps`; PalConv to `vollmer_shades` in `raster/vollmer_spans`, whose
   `vollmer_draw_params` carry the colour added, TEX3's two colours and 3D/TEX's columns:
   `vollmer_columns::even` and `odd` are its GRAPH.ASM's ShadedXLines and ShadedXLines2, the start
   rounded to the column's parity, half the width's columns and one, the steps over that count,
   the columns off the row stepped over, options of the one class. The programs' frame, start and
   O key are `effects/environment_map/vollmer_program`, the base each program's source derives
   from.
   TEX's frames stayed as they were, its tests unchanged. Decided: each start-up answer is a key
   that starts the program again with the answers so far, as TEX's O does: TEX3's O, D for Double
   and T for Two Colours, starting as after Return, N and N; 3D/TEX's O and W for Wobble, its
   third question. 3D/TEX's Double answer is set again each pass by its own draw, so gets no key;
   a run answered Y gives the same 516 passes as N. A pass takes a retrace, they run until the
   card is left, their frame rates at the end left out. TEX3 is built with the TEX directory's
   OBJs, 3D/TEX with its own; each build gives the same 516 passes as its shipped EXE for
   BOINGTOR. The ports match every pass of their reference runs: TEX3's 586 with BOINGTOR, 516
   with each of the cube, CUBOID, TOR4, VDOPC, X and Y, 541 with FACE, 516 answered Y to Double,
   to Two Colours and to both for BOINGTOR, 563 to both for FACE and 516 for X; 3D/TEX's 586 with
   BOINGTOR, 516 with each of the cube, CUBOID, TOR4, VDOPC, X and Y, 513 with FACE, and answered
   Y to Wobble 516 for BOINGTOR and X and 543 for FACE; each a whole cycle of 512. They load TEX's
   files, byte for byte the same in the 3D directory, so no data is new.
   DEMO1 is done (2027-01-01): card 49's fourteenth program, after phongcube, in
   `effects/shaded_solids/spotlit_ball.cc`. Its reference is the program built from X-Sharp 21's
   sources with Open Watcom C 2.0 in DOSBox, as Borland C++ 3.0 was not at hand, with Borland's
   signed chars, int enums and word packing; the changes its sources needed to build there change
   nothing it computes. The port matches every frame of nine reference runs, 13728 in all: 7200 left
   alone, then runs pressing each key, the spotlights and the ambient light one at a time, S eight
   times, twice on passes in a row, the arrows each way, off each side of the screen, toward and
   away to the nearest and farthest, spots switched on before the first pass's keys were read, and
   all of them mixed; eight are pinned in `tests/effects`. What X-Sharp is built of went into the
   lib layout: its rounded product is `fixed_multiply_rounded` in `geometry/fixed_math`, beside the
   truncated one, its quotient the same `fixed_divide`; its transforms, cosines, GENBALL's ball and
   XformAndProjectPObject and SetSpotDirection in `geometry/xsharp_object`; FILLCNVX's fill, the
   textured fill, FILLRECT and DrawPObject in `raster/xsharp_polygons`; COLOR.C's colours,
   INITPAL.C's palette and LIGHTING.C's lights in `screen/xsharp_color`, each with a lib suite;
   mode X's 320x240 is `mode_x` in `screen/display`, 819 rows of memory, its two pages shown by
   start address. Decided along the
   way: the cosine table and the ball are worked out as GENCOS and GENBALL did, in doubles, and
   pinned to COSTABLE.INC's and BALVERT0.INC's numbers, not embedded; the bear and the pattern are
   INITBALL.C's arrays, copied into the program by script; the spots' directions are made length 1
   in doubles, which give the x87's fixed values, each 0.08 or more from the next rounding, so no
   long double is needed; DOUBLE_TO_FIXED adds a half and truncates, so −1 is −65535, and the port
   keeps it; the key list it showed first is skipped, and its blank first page is shown for a
   retrace, as it was; the keys pressed in a pass are read after it is shown, as the program read
   them, so a move pressed twice in a pass moves once, and a key held acts once, as on every card; a
   pass takes a retrace, as ShowPage waited for one. BALVERT0.INC counts 136 vertices where its
   array holds 134, so the program transformed two vertices past it, which no face uses: the port
   transforms the 134. Once projected and rounded, some of the ball's faces are not convex; on
   such a face a side of a fill may give rows past its last, which the program stored past its
   buffer: here they are left out. A texel outside a bitmap, which such a face or texture corners
   past the bitmap give, leaves its pixel as it is, where the program read whatever its memory
   held there. FILLRECT is held to the page, where the library left that to its callers.
7. The group D variants: all five done (2027-01-01), the migration's last item.
   PLASMA2 is done (2027-01-01): a key on PLASMA3 in `effects/plasma/checker_plasma.cc`, as
   planned, as its run is PLASMA3's plasma frame for frame with only its palette and its start
   other. P starts PLASMA2 at the end of the pass it came in, as if the program were started, its
   screen cleared, and P again PLASMA3; Enter still ends a run and starts the one shown again.
   The palette is 32 + Trunc(31·Sin(iπ/128)), 31·Sin(2iπ/128) and 31·Cos(4iπ/128) in the
   software Reals, whose sines of the quarter turns fall short of 1: 62 where doubles give 63, 2
   where they give 1. PLASMA2's first pass is at its first retrace, as PLASMA3's is once the CRT
   unit has timed its delays. A Bas program read only Enter, so
   `bas_program` gains `gallery_keys`, the gallery's keys beside the program's. The port matches
   all 540 passes of PLASMA2's reference run, and 500 frames of a run going from PLASMA3 to
   PLASMA2, back, and through Enter, against both reference runs; three PLASMA2 passes are
   pinned, and PLASMA3's first after P again. Mutations: 14 of 14 killed.
   COPPER3 is done (2027-01-01): not a third program on `color_mix_copper.cc`, as planned, but
   its own source, `effects/copper/sharp_bars_copper.cc`, one program a source; card 9's fourth.
   What it shares with COPPER5 and GFXFX2's COPPER4 is the same code in all three, moved into
   `effects/copper/mix_bars`: the bars drawn into the programs' table of bytes, and the table's
   lines shown in the copper list; their constants stay in each program. Its constants are the
   ones it is shipped with, for fast computers; a line's colour shows from the scanline after it,
   as COPPER5's. The port matches the colour DAC entry 0 took on each scanline of all 559 frames
   of its reference run, and every pixel of each, the cursor in the BIOS's grey, which the
   emulated PC, whose DAC no mode set loaded, left black. Three frames are pinned.
   COPPER4 of 1995 is done (2027-01-01): card 9's fifth, `effects/copper/text_copper.cc`. It
   needed the copper list on two entries, set together, each with lines of its own, and its
   first frame's scanline 0 as the screen held the entry, the BIOS's blue for entry 1, where the
   list had black: for entry 0 the BIOS's colour is black, so COPPER5 and COPPER are unchanged.
   The 49 lines go through the CRT unit's window, which keeps the 25 rows of the screen the
   program started on: they scroll up in the top 25 rows, the last 24 showing over a blank row
   with the cursor, and the rest of the screen as the mode set cleared it; the port writes them
   the same way from `COPPER4.PAS` embedded as it is, renamed `GFXFX2_COPPER4.PAS`. The rainbow
   is worked out in the software Reals, which here give what doubles give. The port matches
   every pixel of all 552 frames of its reference run after the text was written, both entries
   taken scanline by scanline, the cursor blinking in its place. Three frames are pinned.
   Mutations of COPPER3, COPPER4, the bars they share and the copper list: 23 of 24 killed; the
   one left, COPPER4's list a line shorter, is equivalent, as its bars end by line 328 and entry 1
   lights no text below scanline 200.
   STARS is done (2027-01-01): card 32 becomes `effects/blinking_stars/`, STARS first
   (`starry_sky.cc`), the gallery's own stars second (`twinkling_constellations.cc`), their sky
   mode moved from Space to M; the card names the port only, the own effect keeps "after
   STARS2.PAS" in its doc. Its Randomize reads 12:00:00.00, as the programs' time of day starts;
   Enter ends a run and the next is seeded from the time then. The port matches all 1200 frames
   of its reference run, and of a run with Enter at frame 400 the 400 before it and 600 after,
   against a reference run started at that time of day; seven frames are pinned. Mutations: 10
   of 10 killed.
   STRETCH is done (2027-01-01): card 40's seventh, `effects/stretch_scroll/hardware_stretch.cc`,
   after SCR_UP. The screen gained the CRTC's offset, the memory a row starts on from the row
   before, counted at each row's first scanline, and a horizontal retrace hook like the text mode
   canvas's; `screen/offset_list` sets the offset scanline by scanline from its lines, shaped like
   the copper list: line s from scanline s on, as the program writes it in the retrace before,
   the last line's to the screen's end. So a row starting at scanline 2r counts the offset set
   before that scanline: with 40 on the first i + 1 scanlines, row r shows memory row
   min(r, ⌊i/2⌋). The reference frames are the emulated PC's memory shown under the offset its
   log gives for each scanline, by the same rule. After its last roll-up pass the program leaves
   the offset at 0 and writes it no more; the port keeps that pass's lines, 40 on scanlines 0 and
   1: its rows are the same, as only a row's first scanline counts and no row starts on 1. The picture is GFXFX2.PCX, the
   one it was shipped to show. The port matches all 1120 frames of its reference run to its end,
   300 more from its start again, against a run started at 16.00 s, the second its last wait
   went on at, and the 560 of a run with a key in its roll-down, which ended it there; thirteen
   frames are pinned. Mutations of the port, the screen's offset and the offset list: 14 of 15
   killed; the one left, the roll-up ending a pass early, is equivalent, as the picture's first
   rows are the same and the wait after it ends on the same second.

Every port keeps the gallery's rules: exact frames, the original named in its doc comment and in
`THIRD_PARTY_NOTICES.md` with the credit its author asked for, one source per program, its data
embedded and recorded in `ASSET_SOURCE.txt`.
