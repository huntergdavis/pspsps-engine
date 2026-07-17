# Zoomies Future Improvements

Status: **living backlog**. This file ranks proposed work; it is not a list of
shipped features. Update the status and next-step cell when work starts, lands,
or is deliberately rejected. Keep IDs stable so commits, issues, and release
notes can refer to the same item over time.

## Ranking rubric

- **Wow/fun:** 1 = subtle polish, 3 = clearly improves a run, 5 = a
  trailer-grade moment or a reason to play again.
- **Effort:** 1 = less than a day, 2 = one to two days, 3 = three to five days,
  4 = one to two weeks, 5 = multi-week or content-heavy.
- **Risk:** Low = isolated presentation work; Medium = new gameplay state,
  assets, or performance budget; High = core timing, save/replay compatibility,
  or a large content pipeline.
- **Rank score:** `2 * wow/fun - effort - risk penalty`, where Low = 0,
  Medium = 1, and High = 2. A score helps order similarly ready work; it does
  not override a hard dependency or required correctness work.
- **Status:** Backlog, Research, Ready, In progress, Blocked, Shipped, or
  Rejected. Only use Shipped after the feature and its release path are tested.

## Backlog

| ID | Feature | Player value | Wow/fun | Effort | Risk | Score | Dependencies | Status / next step |
|---|---|---|---:|---:|---|---:|---|---|
| RUN-003 | Low-stress rooftop baseline | Makes the default run readable and forgiving, with lower roofs, visible encounters, quiet stretches, and room for future jump mechanics | 4 | 2 | Medium | 5 | Course generator, period-TV framing, runner balance tests | **In progress:** landed in `5b4d676`, `ae06457`, and `6b5439d`; complete manual browser and DuckStation playtests before marking Shipped |
| AUD-001 | Era-aware OOPS and GOOD BOY SFX | Makes the two largest feedback moments land immediately and reinforces the current era | 4 | 3 | Medium | 4 | Licensed sources, resident SPU bank, exact source-era event mapping | **In progress:** implemented and tested on `zoomies-port`; complete manual browser/DuckStation audition before the next release |
| REW-001 | Visible pristine meter and useful full-health treats | Gives clean play a readable goal and stops a full-health pickup from feeling wasted | 5 | 2 | Medium | 7 | Existing pristine multiplier and pickup event; HUD and reward design | **In progress:** full-health bones now grant ten seconds of rainbow invulnerability in `1bdc12d`; prototype the compact pristine meter next |
| AUD-002 | Complete era-aware action SFX | Makes jump, double jump, land, pickup, hazard contact, failure, and finish readable without looking at the HUD | 4 | 3 | Medium | 4 | AUD-001 event route and voice policy | **Backlog:** inventory events, source CC0 cues, define voice priorities, and add one era family at a time |
| AUD-003 | Era-transition stingers | Turns every time jump into a musical punctuation mark instead of only a track switch | 4 | 2 | Medium | 5 | Stable music switching, AUD-001 playback route, direct 1-to-4 transition tests | **Backlog:** author sub-500 ms accents that layer over music without delaying or replaying the transition |
| RUN-001 | ZOOMIES RUSH clean-run payoff | Converts sustained pristine play into a short, spectacular reward state and a score chase | 5 | 3 | High | 5 | REW-001, clear entry/exit rules, fair course envelope, bounded VFX/SFX | **Backlog:** design charge and cash-out rules; Rush must not silently increase speed or invalidate jumps |
| HAZ-001 | Steam-vent rooftop hazard | Adds a readable timed obstacle that changes jump decisions without becoming another red block | 4 | 3 | Medium | 4 | Animation, telegraph SFX, collision tests, fair procedural placement | **Backlog:** prototype one vent with warning, burst, cooldown, and deterministic placement before making era variants |
| VFX-001 | Era-aware demoscene effect toolkit | Enables raster bars, wipes, feedback trails, palette cycling, scanline bends, and screen-covering celebrations in all four styles | 5 | 4 | High | 4 | Fixed VFX budget, ordering rules, pause determinism, hardware performance probes | **Backlog:** implement two reusable bounded primitives and prove 60 Hz before designing a large effect catalog |
| ART-001 | Crisp Munchii sprite recut | Makes the main character read cleanly instead of fuzzy or noisy, especially in the three stylized eras | 4 | 4 | Medium | 3 | Approved frame masters, semantic era palettes, binary-alpha downsample, clipping/contact-sheet checks | **Research:** follow the [recut audit and acceptance gates](MUNCHII_SPRITE_RECUT_PLAN.md); source ghosts or clipped limbs may need manual repair |
| ART-002 | Animated era-aware treats and hazards | Makes pickups and threats feel alive and easier to read at speed | 3 | 2 | Low | 4 | Existing final sprites, deterministic frame clock, render budget | **Backlog:** add a short anticipation/glint cycle without changing collision bounds |
| VFX-002 | Runner juice pass | Adds jump dust, landing squash, hit recoil, pickup sparks, and restrained speed trails | 4 | 3 | Medium | 4 | Shared presentation events and VFX toolkit rules | **Backlog:** ship one readable effect per action; avoid constant overlays and preserve input clarity |
| ENV-001 | Parallax era districts | Makes distance feel like travel through distinct places rather than a repeating roof strip | 5 | 4 | Medium | 5 | Authored district kit, deterministic transitions, VRAM/packet budget | **Backlog:** build one landmark district per era and test repetition over long runs |
| NAR-001 | Failure postcards | Turns a failed run into a quick joke and gives each era more personality without slowing restarts | 4 | 2 | Low | 6 | Small art/text set and result-screen selector | **Backlog:** draft 3 concise cards per era; always allow immediate restart |
| COL-001 | Collect the letters ZOOMIES | Adds a run-long optional objective, risk/reward routes, and a strong completion payoff | 4 | 3 | Medium | 4 | Pickup event contract, fair placement, HUD slots, reward definition | **Backlog:** prototype letters as optional placements that never replace required treats or safe landing space |
| NAR-002 | Silly era cutscenes | Gives Munchii and the time-travel premise memorable character moments | 5 | 5 | Medium | 4 | Story beats, art/audio pipeline, skip support, release-size budget | **Backlog:** write one 10-15 second cold open and one ending animatic before committing to a campaign's worth |
| RUN-002 | Rooftop boss chase | Provides a climactic authored skill test and a reason to master movement | 5 | 5 | High | 3 | More hazard vocabulary, authored level scripting, boss animation/SFX, checkpoints | **Backlog:** defer until at least two regular hazards and Rush prove the core action has depth |
| SYS-001 | Shareable run seeds | Lets players race the same deterministic course and creates low-cost daily challenges | 4 | 3 | Medium | 4 | Stable generator version, seed entry/share UI, replay compatibility policy | **Backlog:** expose a short seed code and generator version; do not promise cross-version identity yet |
| SYS-002 | Best-run ghost | Makes improvement visible and creates asynchronous competition without network play | 5 | 5 | High | 3 | Stable replays/seeds, compact recording, desync detection, save migration | **Backlog:** first record and replay one local input stream with a visible invalid/desync state |

## Suggested order after AUD-001

1. **REW-001:** reveal the existing pristine system and make every treat worth
   taking. This adds a reason to play well for modest scope.
2. **AUD-002:** finish the basic action vocabulary while the resident-audio
   route, licenses, and test approach are fresh.
3. **AUD-003:** make the health-as-time-travel transition itself unmistakable.
4. **HAZ-001:** add one new decision to the run and validate the content path.
5. **RUN-001:** turn those systems into a marquee clean-play payoff.
6. **VFX-001** and **VFX-002:** build reusable spectacle around proven events.
7. Start the larger content tracks only after repeat runs show which of them
   solve a real pacing problem.

ART-001 can proceed in parallel with code work, but it should not block the
smaller gameplay improvements unless a source frame is visibly broken.

## Jaded wow-factor red team

Every proposal must survive these questions before implementation:

1. **Will a player notice it without release notes?** A hidden multiplier or a
   technically sophisticated effect with no readable payoff does not count.
2. **Does it strengthen Zoomies' identity?** Prefer ideas that make
   health-as-time-travel, Munchii, rooftops, or clean running more memorable.
   Generic particles and generic collectibles are not sufficient by themselves.
3. **Is it fun on the tenth run?** A joke or takeover can be loud once and
   irritating thereafter. Repeated scenes need variety, brevity, and a skip.
4. **Does it add a decision or only noise?** Gameplay work should create timing,
   route, or risk/reward choices. Presentation work should clarify or celebrate
   those choices.
5. **Does spectacle steal control?** Keep screen-covering pauses rare. Normal
   transitions, stingers, trails, and Rush feedback must preserve immediate
   input and must not obscure the next landing.
6. **Can all four eras be excellent?** Do not multiply a weak feature by four.
   Prove one complete version, define the shared contract, then author era
   variants with genuinely different rhythm, palette, typography, and sound.

### Current skeptical verdict

- The strongest near-term idea is **REW-001**, because the pristine multiplier
  already exists but is invisible and full-health treats currently lack payoff.
- **RUN-001** can become a signature feature, but only if it rewards control and
  route choice. An automatic speed-up with more visual clutter would make the
  game harder, not more fun.
- **VFX-001** is valuable as a small reusable toolkit. A catalog of effects made
  before the gameplay events are settled would be expensive decoration.
- Cutscenes, a boss, and ghosts can be excellent, but each has enough content or
  compatibility cost to bury several smaller improvements. Require a playable
  prototype gate before scaling any of them.
- Do not make collision rules, input timing, or safe geometry differ by era.
  The graphics may time-travel; the player's learned controls should not.

## Maintenance rule

When an item starts, link its design document, branch, or first commit in the
status cell. When it ships, record the release tag there. New ideas receive a
stable category ID and all rubric fields before entering the suggested order.
Re-score the table after each release or any major change to the core loop.
