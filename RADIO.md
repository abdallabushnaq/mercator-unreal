# Traffic control: the plan

Ticket #32. The names, the conversation and its voices are in the game; most ships still have to be recorded (section 7). Decisions are in `DESIGN.md`, the sentences in `Data/sentences.md`, the rules in `Talk.h`.

- **What you hear is true.** Mass, containers, distance, height, dock and lane are measured when somebody says them. No number may stand in `Data/sentences.md`; a test checks both, for a whole voyage of every ship.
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

- Parts of sentences, each spoken alone, which the game joins: section 8. Each is spoken three times, up to six when it is not good. Speech recognition checks words and numbers; of the takes the one wins that has no gap and the usual speed of this person. Nobody can check thousands by ear.
- Real hesitations are *uh* and *ehm*; *um* is so-so, *em*, *erm* and *er* are bad, *hmm* and dots are a short pause. Only the normal speed is natural.
- Pauses before an answer and between two parts are made by the game, a little different every time.

**State, 2027-01-02.** *Heron*, Halden Control and Halden lane one have their parts. All others are only text on the screen until `Night.bat` has recorded them. The 1,359 whole sentences of the first recording (`Voices/*.ogg`, `Data/voices.json`, and the calls in `Data/radio.json`) are no longer used by the game; they go away when the user likes the joined ones.

**How to direct the model.** From the [cookbook of VoxCPM2](https://voxcpm.readthedocs.io/en/latest/cookbook.html), and what we learned:

- The direction stands in brackets before the text. With a cloned voice it changes only feeling, speed and manner, not the person. Their example: "speaking very fast, bright and full".
- *Quiet*, *low volume* and *breathy* are directions for a soft, whispering voice. Our mood *calm* was "calm and quiet, close to the microphone", and the captain of *Heron* whispered in some sentences ("We're forty-one kilometres out."). So never say quiet; say that the voice is full and clear.
- A new person is described with a base (age, gender, role), a texture (low, raspy) and a manner (feeling, speed, situation), all in one direction.
- The sample for cloning must be clean and at least 5 seconds long.
- Marks in the text make sounds that are no words: `[Uhm]`, `[sigh]`, `[laughing]`, `[Surprise-wa]`, `[Dissatisfaction-hnn]`. Few of them, never several in one sentence, in small letters where the cookbook has them. The user finds `[Uhm]`, `[sigh]` and our written "Uh," and "Ehm," all natural (2027-01-02), so we use all of them. In `Data/sentences.md` they are written `<Uhm>` and `<sigh>`.
- Every take is a little different, also with the same direction. So a check has to find the ones that do not fit: words, numbers, speed, pauses.

**Names.** A ship says its name once. Who has just closed one talk and begins the next does not say it in both: `TakeDock` has no name, `CallLane` has it. A name at the end stands behind a comma.

**What was tried, 2027-01-01**

| Model | Licence | The user |
|---|---|---|
| **VoxCPM2** | Apache 2.0 | **chosen**: accents and ages are right, the same person stays the same, a friendly direction is best, seven moods can be told apart |
| Ming-3.0-tts 0.5B | MIT | a cloned conversation is amazing. Invented people sound good and all different, but have no accent and no clear age, also when they are cloned from VoxCPM2. Silent when the sample is longer than about 9 seconds |
| ZONOS3-Mini | Apache 2.0 | acceptable, dropped; also needs 18 GB on the graphics card |
| Chatterbox, and Turbo | MIT | too stiff to be human, dropped; not developed further since August 2026 |

**No formant filter.** Shifting the real formants (rubberband) sounded bad, moving five resonances (Unreal forum, topic 2719646) changed almost nothing. Unreal has no node for it.

## 8. Voices for traders who fly everywhere (on trial)

Traders will fly from station to station, take any free dock, and carry every kind of container: full, half full or empty. There will be about 400 stations and many more ships. The recordings of section 7 hold the names and numbers of 11 fixed ships, so most of them become wrong.

**1. A sentence is a template with places** (the user, 2027-01-02). New ones are easy to add, and there should be many:

> Hello, {station} Control! | Hauler Heron here. | We're {distance} kilometres out, | and braking. | We've got {count} containers on board.
> Morning, {station} Control! | Hauler Heron here. | We're {distance} kilometres out, | and braking. | What lane can we use?
> {station} Control, | good afternoon! Hauler Heron calling. | We're {distance} kilometres out. | Can you assign a free lane to us?

**2. The parts between two `|` are recorded alone**, once for every voice, and used in every sentence. Rules of the user:

- Every part has two or three words or more. Single words sound worse. So a number stays with the words around it, and a station is always "Halden Control".
- The timing is the difficult part: no pause inside of a phrase, a short one after a comma, a longer one after a full stop. Of five takes the one is used that has no gap and the speed of the others.

All sentences are in `Data/sentences.md`, with the conditions when they are true.

- A number stands apart from the text before it: "Our mass is | two thousand three hundred tons." So the text has several wordings, and the number fits behind each. The user heard that the same mass sentence every time sounds strange.
- **Hesitations** are parts of their own, "Ehm, let me see.", and come before a number or at the beginning, never in a permission.
- **One mood** for every speaker for now (`mood` in `Data/people.json`). A known sentence in another mood sounds strange.

**Only what is needed now is recorded.** The test `Talk` writes which ship comes to which dock with which load. From that and the sentences, `Tools/join_voices.py` calculates the parts of every speaker:

| | Today | If every ship could fly everywhere |
|---|---|---|
| A ship | 135 | 242 to 318 |
| A lane | 72 | 133 |
| Control | 23 to 59 | 47 to 79 |
| All 25 speakers | 2,394 | about 4,600 |

**After a new ship, station, route or sentence:** `Tools/build.sh test Talk`, then `Tools/build.sh voices parts`. It records only what is missing, says who has no voice yet, and can be stopped and started again. `python Tools/join_voices.py missing` only tells. Without a person are now: Lantern lane two, Halden lane four, Meridian lanes eight to ten; no ship flies there today.

Every station has its own ten channels: Lantern 11 and 12, Halden 21 to 24, Meridian 31 to 40.

**3. What is said must be true.** "Morning" only in the morning. Distance is measured, so it is different every time; many sentences do not mention it. Mass is rounded to 100 tons. An empty ship does not say "zero containers", it has sentences of its own.

**4. A recording belongs to a person**, not to a ship or a station: who works in a lane can do that at every station. So 25 people can be enough.

**5. Nothing breaks when a recording is missing**: the game takes another sentence. So new stations and sentences can come before their recordings.

**To listen:** `Tools/build.sh voices talk "Hauler Heron" Halden 1 20 2100` joins a whole visit to `Saved/Voices/talk.wav`; `SEED=2` in front of it takes other sentences.

**In the game** (`FTraffic::Speak`, `FTalk`, `FMusic::Join`): when a call begins, the game takes a sentence that is true now and has a recording for each part, and not the one of last time. Sometimes it puts a hesitation in. Without a recording the sentence is only written. New calls are `DriveBack`, `LaneFree` and the answer of the lane; the main drive waits until the ship has repeated its permission. Free docks come with #17. `mercator.Talk` is the loudness of the voices.
