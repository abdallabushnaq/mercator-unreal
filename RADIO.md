# Traffic control: the plan

Ticket #32. The names, the conversation and its voices are in the game; some wordings are still to be recorded (section 7). Decisions are in `DESIGN.md`, the sentences in `Data/radio.json`, the rules in `Talk.h`.

- **What you hear is true.** Mass, containers, distance, height, dock and lane are measured when somebody says them. No number may stand in `Data/radio.json`; a test checks both, for a whole voyage of every ship.
- **Talking takes time.** An answer comes 1 to 3 seconds later. So a ship asks early, and does nothing that needs a permission before it has repeated it or heard it.
- **Always friendly, no jokes.** One recognizes a joke the second time.

## 1. Names

| Who | Name | Spoken |
|---|---|---|
| Ship | its type and a bird: *Hauler Heron*, *Courier Swift*, *Heavy hauler Albatross* | at the first call to somebody "Hauler Heron", then "Heron" |
| Station | *Lantern* (150 people), *Halden* (1200), *Meridian* (4500) | "Meridian Control" |
| Dock | a number; its lane and its arm have the same one | "dock seven", "lane seven" |

## 2. Who talks

- **The ship**: always the same voice.
- **Control** of the station gives the dock, far outside, and sends the ship to the frequency of its lane.
- **The lane**: every lane has its own partner, who looks after the lane, the dock and its arm.

One hears only what the selected ship hears. Every ship has a partner for itself, so nobody waits until others have finished. All conversations go on while nobody listens: who chooses a ship in the middle of a sentence hears the rest of it. A small wave beside the name shows on which ships somebody talks.

## 3. What real traffic control does

Looked up in the manual of British aviation (CAP 413) and the Standard Marine Communication Phrases of the IMO (resolution A.918(22)):

| There | Here |
|---|---|
| First who is called, then who calls, where, and what one wants | "Halden Control, Hauler Heron, 41 kilometres out and braking, with twenty containers. Requesting a dock." |
| "Contact Tower 118.7": approach hands over to the tower | Control hands over to the lane |
| Permissions, heights, runways and frequencies are repeated, with the name | the same for dock, lane, height, departure and main drive |
| Ships are asked for their draught, big aircraft say "heavy" | the mass in tons: the arm catches a heavy ship more slowly |
| "Report final", and the permission to land comes after the report | "Report main drive off", then "cleared to dock" |
| Shipping avoids "may" and "can", they are ambiguous; "continue approach" is no permission | a permission always says *cleared*, *approved* or *you have permission* |

## 4. Arriving

| What the ship does | Radio |
|---|---|
| the main drive brakes, 41 km outside | asks Control for a dock: distance, containers |
| | Control gives the dock and the frequency of the lane, the ship repeats it |
| | calls the lane, which keeps it 240 m above the lane; the ship repeats the height |
| the main drive is off | says so, and its mass |
| comes down into the lane | the lane clears it to the dock, the ship repeats it. **Before that it stays up** |
| the arm holds it | "thrusters off, please", and the answer |
| latches are locked | welcome |

## 5. Leaving

| What the ship does | Radio |
|---|---|
| loaded, tanks full; the last tugs fly home | asks for departure: containers, mass |
| | the lane approves, the ship repeats it. **Before that, and before all tugs are at home, the arm does not begin** |
| the arm has let go | "you are free" |
| is in the lane, the reactors start | asks for the main drive; the lane approves, the ship repeats it. **Before that the drive does not burn** |

## 6. Later

- **Waiting for a dock, and being turned away**: with #17. Today there are fewer ships than docks.
- Radio effect: narrow, a little distorted, a click at the beginning and the end, a faint hiss.
- Music is silent while somebody talks to this ship.

## 7. Voices

**One list of people**, `Data/people.json`: 25 invented people with age, accent and how often they hesitate, and later the picture, so that voice and face fit. `cast` says who speaks for which ship, Control and lane; nobody has two jobs.

**The model is VoxCPM2** (Apache 2.0). It invents a person from a description once; the sample in `Voices/People` is cloned for every sentence from then on, so keep it. No real person is copied. It needs 1.8 seconds for a second of speech and 6 GB on the graphics card.

**What is recorded**

- Every sentence is one recording with its numbers. A ship and its partners need 160, and about 38 more with a hesitation.
- Every call has 8 wordings, each with its mood: loud while the main drive burns, later calmer. Few people with many wordings are better than many people who all say the same.
- Every sentence is spoken twice, up to five times when it is not understood. Speech recognition checks words and numbers, and the take with the most melody wins. Nobody can check thousands by ear.
- Real hesitations are *uh* and *ehm*; *um* is so-so, *em*, *erm* and *er* are bad, *hmm* and dots are a short pause. Only the normal speed is natural.
- Pauses before an answer are made by the game, of another length every time.

**How.** The test `Talk` writes everything that can be said to `Saved/Voices/wanted.json`. `Tools/build.sh voices record "Hauler Heron"` speaks what is missing of one ship and its partners, `voices night` that of all ships: `Voices/*.ogg`, and the list `Data/voices.json`. In `Data/radio.json`, `~` is a place for a hesitation and `^` one for an *ehm* or *uh* at the beginning. When some wordings of a call have no recording yet, others are said; a call without any is only written on the screen. `mercator.Talk` is the loudness of the voices.

**State, 2027-01-02.** 1,359 recordings, every ship can speak in every call. *Heron*, *Albatross* and *Pelican* have all 8 wordings, the other eight ships the first 4 (*Wren* and *Plover* miss one sentence each). The rest takes about 5 hours. "Thrusters off. Thank you! Tern." is hard to understand.

**Limit: every ship has a fixed dock.** Names, dock, mass, load and distance are inside of the recordings; 794 of 1,359 say the number of a dock or lane. When ships get any free dock (#17), the sentences that are missing are only text on the screen. Then either more is recorded, or fewer calls say a number, or sentences are joined from pieces. See #32.

**What was tried, 2027-01-01**

| Model | Licence | The user |
|---|---|---|
| **VoxCPM2** | Apache 2.0 | **chosen**: accents and ages are right, the same person stays the same, a friendly direction is best, seven moods can be told apart |
| Ming-3.0-tts 0.5B | MIT | a cloned conversation is amazing. Invented people sound good and all different, but have no accent and no clear age, also when they are cloned from VoxCPM2. Silent when the sample is longer than about 9 seconds |
| ZONOS3-Mini | Apache 2.0 | acceptable, dropped; also needs 18 GB on the graphics card |
| Chatterbox, and Turbo | MIT | too stiff to be human, dropped; not developed further since August 2026 |

**No formant filter.** Shifting the real formants (rubberband) sounded bad, moving five resonances (Unreal forum, topic 2719646) changed almost nothing. Unreal has no node for it.
