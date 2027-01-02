# What is said on the radio

Every line is one sentence that somebody can say. A `|` is the place where two recordings meet: every part between two of them is recorded once for each voice and used in all sentences that have it.

- `{me}` is the full name of the ship that speaks, "Hauler Heron", and `{short}` its short name, "Heron". Every voice has its own, so it costs nothing.
- `{ship}` is the ship that the station talks to: "Hauler Heron".
- `{station}`, `{dock}`, `{channel}`, `{distance}`, `{count}`, `{good}` and `{mass}` are values. A part with a value is recorded for every value.
- `[...]` at the beginning: only said when it is true. `[empty]` no container, `[loaded]` at least one, `[half]` from one third to two thirds full, `[full]` every place taken, `[mostly]` more than half of the containers have the same good, `[morning]` 5 to 12, `[afternoon]` 12 to 18, `[evening]` 18 to 5.

Rules, checked by `python Tools/join_voices_test.py`: no part is a single word. A name that closes a sentence stands behind a comma, "We're ready for the arm, Heron.", or the voice makes a pause before it. A number stands apart from the text before it: "Our mass is | two thousand three hundred tons." A part has one value at most. Every call has a sentence without a condition. A permission always says *cleared*, *approved* or *permission*.

## Hesitations

Recorded as parts of their own, and never in a permission or when something is repeated. How often somebody has one is `often` in `Data/people.json`, never twice in a row.

Before a part with a number, when it has to be looked up (`AskDock`, `GiveDock`, `DriveOff`, `AskLeave`):
- Ehm, let me see.
- Uh, one moment.
- Ehm, let me check.
- Wait, uh, here it is.
- <Uhm> one moment.
- <Uhm> let me see.

At the beginning, when somebody is nervous (`AskDock`, `CallLane`, `AskLeave`, `AskDrive`):
- Uh, okay.
- Ehm, yes.
- Uh, right, so.
- <Uhm> okay.

## Moods

One for every speaker for now, `mood` in `Data/people.json`. The user: when a sentence that one knows comes back in another mood, it sounds strange.

`<Uhm>` and `<sigh>` are sounds that the voice model makes, in the whole document. The sigh stays rare, or it annoys.

## AskDock: the ship asks Control for a dock, far outside and braking

- [loaded] Hello, {station} Control! | {me} here. | We're {distance} kilometres out, | and braking. | We've got | {count} containers on board. | Could we get a dock, please?
- [morning] Morning, {station} Control! | {me} here. | We're {distance} kilometres out, | and braking. | What lane can we use?
- [afternoon] {station} Control, | good afternoon! {me} calling. | We're {distance} kilometres out. | Can you assign a free lane to us?
- [evening] {station} Control, | good evening! {me} calling. | We're on our way in. | Is there a free dock for us?
- {station} Control, | this is {me}. | We're braking, and we'd like a dock, please.
- [loaded] {station} Control, | {me} here. | We're bringing | {count} containers on board. | Where would you like us?
- [mostly] {station} Control, | hello! This is {me}. | We're carrying | {count} containers on board. | It's mostly {good}. | Could we get a dock, please?
- [full] {station} Control, | {me} here. | We're full to the last place. | We've got | {count} containers on board. | Is there a free dock for us?
- [half] {station} Control, | {me} calling. | We're about half full this time. | We're bringing | {count} containers on board. | What lane can we use?
- [empty] Hello, {station} Control! | {me} here. | We're {distance} kilometres out, | and braking. | We're empty this time. | Could we get a dock, please?
- [empty] {station} Control, | this is {me}. | No cargo today, we've come to load. | Can you assign a free lane to us?
- {station} Control, | nice to see your lights! {me} here. | We're {distance} kilometres out. | Could we get a dock, please?
- {station} Control, | {me} is calling. | We're on our way in, and the drive's braking. | Do you have a dock for us?

## GiveDock: Control gives the dock and the channel of its lane

- Hello, {ship}! | Dock {dock} is free for you. | Please switch to channel {channel}.
- {ship}, | good to hear you. | You've got dock {dock}. | Please switch to channel {channel}.
- {ship}, | welcome! Let me see. | Dock {dock} is free for you. | Your lane is on channel {channel}.
- Hello, {ship}! | We've got a place for you. | You've got dock {dock}. | Your lane is on channel {channel}.
- [morning] {ship}, | good morning! | Dock {dock} is free for you. | Please switch to channel {channel}.
- [evening] {ship}, | good evening! | You've got dock {dock}. | Please switch to channel {channel}. | They're waiting for your call.
- {ship}, | yes, I can see you. | Dock {dock} is free for you. | Your lane is on channel {channel}. | They'll take you in.
- {ship}, | of course. | You've got dock {dock}. | Please switch to channel {channel}. | Have a good stay!

## TakeDock: the ship repeats dock and channel. Without its name, it says that at once to the lane

- We're going to dock {dock}. | Switching to channel {channel}. | Thanks a lot!
- Dock {dock}, understood. | Switching to channel {channel}. | Thank you, Control!
- Thank you, Control! | Dock {dock}, understood. | Switching to channel {channel}. | We're on our way.
- Wonderful, thank you! | We're going to dock {dock}. | Switching to channel {channel}. | Have a good day!
- Dock {dock}, understood. | Switching to channel {channel}. | Have a good day, Control!
- That's good to hear. | We're going to dock {dock}. | Switching to channel {channel}. | Many thanks, Control!

## CallLane: the ship calls its lane, on the new channel

- Hello, lane {dock}! | {me} here. | We're on our way to you, still braking.
- Hello, lane {dock}! | This is {me}. | Control has sent us to you.
- Hi there! | Is this lane {dock}? | {me} here. | We're still braking.
- [morning] Good morning! {me} here. | We're going to dock {dock}. | The main drive's still braking.
- [afternoon] Good afternoon! {me} here. | We're going to dock {dock}. | The main drive's still braking.
- [evening] Good evening! {me} here. | We're going to dock {dock}. | The main drive's still braking.
- Hello, lane {dock}! | {me} is coming your way. | We're still braking.

## LaneAnswers: the lane keeps the ship above itself

- Hello, {ship}! | I can see you. | Please stay two four zero metres above the lane. | Tell me when your main drive's off.
- {ship}, | nice to have you here. | Please stay two four zero metres above the lane. | Report main drive off, please.
- Hello, {ship}! | This is lane {dock}. | Come in two four zero metres above the lane. | Report main drive off, please.
- {ship}, | there you are! | Please stay two four zero metres above the lane. | Call me when the main drive's off.
- {ship}, | I've got you on my screen. | Come in two four zero metres above the lane. | Tell me when your main drive's off.
- {ship}, | welcome! This is your lane. | Please stay two four zero metres above the lane. | And then tell me when the drive's off.

## LaneBack: the ship repeats the height

- Two four zero metres above the lane. | We'll tell you when the main drive's off, {short}.
- We'll stay two four zero metres above the lane. | You'll hear from us when the drive's off, {short}.
- Okay, understood. | Two four zero metres above the lane. | We'll report main drive off, {short}.
- Two four zero metres above the lane. | No problem, we'll call you, {short}.
- {short} will do that. | We'll stay two four zero metres above the lane. | We'll report main drive off.
- Thank you! | We'll stay two four zero metres above the lane. | We'll tell you when the main drive's off.

## DriveOff: the main drive is off, and the arm has to know the mass

- {short} here. Main drive's off, | we're on thrusters now. | Our mass is | {mass} tons.
- This is {short} again. | The main drive's off. | We weigh | {mass} tons.
- Hello again! {short} here. | The main drive's off, and it's nice and quiet. | For your arm, we're at | {mass} tons.
- {short} here. We've switched off the main drive. | For your arm: | our mass is | {mass} tons.
- [empty] {short} here. Main drive's off, | we're on thrusters now. | We're light today, all empty. | Our mass today is | {mass} tons.
- [full] {short} here. Main drive's off, | we're on thrusters now. | We're heavy today. | Our mass is | {mass} tons.
- This is {short}. | Main drive's off, and we're ready to come in. | We weigh | {mass} tons.

## ComeIn: the lane clears the ship to its dock

- Thank you, {ship}. | {mass} tons, got it. | You're cleared to dock {dock}. | The arm will catch you.
- {mass} tons, got it. | {ship}, | you're cleared to dock {dock}. | Nice and easy, please.
- {ship}, | that's fine. | {mass} tons, got it. | You're cleared to dock {dock}.
- Thank you, {ship}. | {mass} tons, got it. | The arm is set. | You're cleared to dock {dock}. | Take your time.
- {mass} tons, got it. | {ship}, | the arm is set. | You're cleared to dock {dock}. | Come on down!
- {ship}, | the lane is yours. | {mass} tons, got it. | You're cleared to dock {dock}.

## ComesIn: the ship repeats it

- Cleared to dock {dock}. | Here we come, {short}.
- Cleared to dock {dock}. | We're coming down, {short}.
- Thank you! | Cleared to dock {dock}. | {short} is coming in.
- Cleared to dock {dock}. | See you in a moment! {short}.
- That's good to hear. | Cleared to dock {dock}. | Nice and easy, {short}.
- Cleared to dock {dock}. | Thanks a lot! {short}.

## Got: the arm holds the ship

- {ship}, | the arm's got you. | Thrusters off, please.
- {ship}, | I've got you. | Thrusters off, please, and I'll bring you in.
- There we are! | {ship}, | the arm's holding you. | Keep your thrusters off now, please.
- Got you! | Thrusters off, please, and let me do the rest.
- {ship}, | that was a nice approach. | The arm's got you. | Thrusters off, please.

## ThrustersOff: the ship answers

- Thrusters are off, {short}.
- All thrusters are off. | Thank you! {short}.
- Okay, our thrusters are off. | {short} is in your hands.
- All thrusters are off. | It's all yours, {short}.
- Thrusters are off. | Gently, please! {short}.

## Locked: the latches are locked

- {ship}, | your latches are locked. | Welcome to {station}!
- That's it, you're docked. | All latches are locked. | Good to have you here!
- {ship}, | all latches are locked. | Have a good time here!
- And you're in! | {ship}, | your latches are locked. | Welcome to {station}!
- {ship}, | you're docked. | All latches are locked. | Welcome, all of you!

## Docked: the ship says thank you

- It's good to be here. | Thank you! {short}.
- Thanks a lot! {short} is docked.
- We're docked. | Thanks for your help! {short}.
- Nice work with the arm! | Thank you! {short}.
- <sigh> Docked at last. | That was very smooth, {short}.
- We're docked. | Now a coffee would be nice, {short}.
- We're docked. | <sigh> Now a coffee would be nice, {short}.

## AskLeave: the ship is ready and asks to leave

- [loaded] Hello, lane {dock}! | {me} here. | We're carrying | {count} containers on board. | Our mass is | {mass} tons. | We'd like to leave, please.
- This is {me}. | We're ready to go, and our tanks are full. | We weigh | {mass} tons. | Requesting departure, please.
- Hello, lane {dock}! | {me} is ready. | Our mass today is | {mass} tons. | May we leave, please?
- [morning] Good morning! {me} here. | Our tanks are full. | Our mass is | {mass} tons. | We'd like to leave, please.
- [evening] Good evening! {me} here. | Our tanks are full. | We weigh | {mass} tons. | We'd like to leave, please.
- [full] Hello, lane {dock}! | {me} here. | We're full to the last place. | Our mass today is | {mass} tons. | Requesting departure, please.
- [half] Hello, lane {dock}! | {me} here. | We're about half full this time. | Our mass is | {mass} tons. | May we leave, please?
- [empty] This is {me}. | We're leaving empty this time. | We weigh | {mass} tons. | Requesting departure, please.
- [mostly] This is {me}. | We've got | {count} containers on board. | It's mostly {good}. | Our mass today is | {mass} tons. | We'd like to leave, please.

## MayLeave: the lane approves

- {ship}, | your departure's approved. | The arm will take you out.
- {ship}, | yes, of course. | You've got permission to leave. | The arm will take you out.
- {mass} tons, got it. | {ship}, | your departure's approved. | Hold on, please!
- Thank you, {ship}. | {mass} tons, got it. | The arm is set. | Your departure's approved.
- {ship}, | it was nice to have you here. | Your departure's approved. | I'll take you out with the arm.
- {ship}, | everything looks good. | You've got permission to leave. | I'll take you out with the arm.

## ReadyForArm: the ship repeats it

- Departure approved. | We're ready for the arm, {short}.
- Approved to leave, thank you! | Ready when you are, {short}.
- Departure approved. | {short} is ready for the arm.
- Approved to leave, thank you! | Everybody's holding on, {short}.
- Thank you! | Departure approved. | You can take us out, {short}.

## Free: the arm has let go

- {ship}, | the arm has let you go. | You're free!
- {ship}, | the arm's off. | Fly safely!
- And you're free! | {ship}, | the lane is yours.
- {ship}, | the arm's off. | You're free to go.
- {ship}, | the arm has let you go. | Take it slowly, please.

## AskDrive: the ship asks for the main drive

- {short} here, we're in the lane. | Could we have the main drive at the end of it, please?
- This is {short}. | Our reactors are starting. | Requesting main drive, please.
- {short} is in the lane. | Requesting main drive, please.
- This is {short}. | We're on our way out. | May we start the main drive at the end of the lane?
- {short} here. The reactors are starting. | May we start the main drive at the end of the lane?

## MayDrive: the lane approves it

- {ship}, | main drive approved at the end of the lane. | Have a good journey!
- {ship}, | you've got permission for the main drive, | at the end of the lane. | Travel safely!
- {ship}, | yes, main drive approved at the end of the lane. | See you soon!
- {ship}, | main drive approved at the end of the lane. | Tell me when the lane is free.
- {ship}, | you've got permission for the main drive, | but only at the end of the lane, please.

## DriveBack: the ship repeats it

- Main drive at the end of the lane. | Thank you! {short}.
- At the end of the lane, understood. | Thanks for everything! {short}.
- Main drive at the end of the lane. | We'll tell you when the lane is free, {short}.
- At the end of the lane, understood. | We'll report the lane free, {short}.

## LaneFree: the ship has left the lane

- This is {me}. | Lane {dock} is free.
- {me} here. | We're out. | Lane {dock} is free.
- {short} here, we've left the lane. | Lane {dock} is free. | Thank you, and goodbye!
- Lane {dock} is free. | See you next time! {short}.
- This is {short}. | Lane {dock} is free. | Have a quiet shift!

## Goodbye: the lane confirms it

- {ship}, | confirming, lane {dock} is free. | Thank you, and have a good flight.
- Thank you, {ship}. | Confirming, lane {dock} is free. | Have a good journey!
- {ship}, | confirming, lane {dock} is free. | Come back soon!
- Thank you, {ship}. | Confirming, lane {dock} is free. | All the best from {station}!
- {ship}, | confirming, lane {dock} is free. | Fly safely!
