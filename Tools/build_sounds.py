"""Makes the MetaSound /Game/Sounds/MS_Ship: what the crew hears inside a ship. Run by Tools/build.sh sounds. Nearly all of it is calculated while the game runs; only the blows at the dock are recordings (Sounds/).

Source/MercatorUnreal/ShipSound.h decides what is heard and how loud, AMercatorEars sets the inputs of this sound. Low notes get some company
one and two octaves higher, or a laptop would play nothing of them.
"""
import unreal

PATH, NAME = "/Game/Sounds", "MS_Ship"
SUB = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem)
OK = unreal.MetaSoundBuilderResult.SUCCEEDED
LOW, HIGH, BAND = 0, 1, 2  # of a biquad filter
PINK, WHITE = 0, 1
# the mix: how loud every noise is beside the others
LOUD = {"vents": .5, "reactor": .075, "pumps": .3, "drive": .6, "gas": .36, "valve": .30, "groan": .42, "tug": 2.4, "container recorded": .8, "container": 1.1, "claws": 1.35, "latch": .77, "hit": .55, "music": .155, "talk": .9}

b, on_play, on_finished, speakers, result = SUB.create_source_builder("Ship", unreal.MetaSoundOutputAudioFormat.STEREO, False)
if result != OK:
    raise RuntimeError("no builder")


def right(result, what):
    if result != OK:
        raise RuntimeError("cannot " + what)


def literal(value):
    if isinstance(value, unreal.Object):
        return SUB.create_object_meta_sound_literal(value)
    if isinstance(value, bool):
        return SUB.create_bool_meta_sound_literal(value)[0]
    if isinstance(value, int):
        return SUB.create_int_meta_sound_literal(value)[0]
    return SUB.create_float_meta_sound_literal(value)[0]


def node(kind, out, version=1, **pins):
    """A node with its pins set: a number, or the output of another node. Spaces in names are written as _. Gives its output."""
    name = unreal.MetasoundFrontendClassName()
    for key, value in zip(("namespace", "name", "variant"), kind):
        name.set_editor_property(key, value)
    n, result = b.add_node_by_class_name(name, version)
    right(result, "add %s" % (kind,))
    for pin, value in pins.items():
        pin = pin.replace("_", " ")
        handle, result = b.find_node_input_by_name(n, pin)
        right(result, "find %s of %s" % (pin, kind[1]))
        right(b.connect_nodes(value, handle) if isinstance(value, unreal.MetaSoundBuilderNodeOutputHandle) else b.set_node_input_default(handle, literal(value)), "set %s of %s" % (pin, kind[1]))
    found = []
    for name in out if isinstance(out, tuple) else (out,):
        handle, result = b.find_node_output_by_name(n, name)
        right(result, "find %s of %s" % (name, kind[1]))
        found.append(handle)
    return found if isinstance(out, tuple) else found[0]


def number(name, value, seconds=.08):
    """An input of the whole sound that never jumps."""
    lit, kind = SUB.create_float_meta_sound_literal(value)
    handle, result = b.add_graph_input_node(name, kind, lit)
    right(result, "add the input " + name)
    return node(("UE", "InterpTo", "Audio"), "Value", Interp_Time=seconds, Target=handle) if seconds else handle


def moment(name):
    lit = SUB.create_bool_meta_sound_literal(False)[0]
    handle, result = b.add_graph_input_node(name, "Trigger", lit)
    right(result, "add the input " + name)
    return handle


def noise(kind, seed): return node(("UE", "Noise", "Audio"), "Audio", Seed=seed, Type=kind)
def sine(hertz): return node(("UE", "Sine", "Audio"), "Audio", Frequency=hertz)
def times(audio, factor): return node(("UE", "Multiply", "Audio by Float"), "Out", PrimaryOperand=audio, AdditionalOperands=factor)
def shaped(audio, curve): return node(("UE", "Multiply", "Audio"), "Out", PrimaryOperand=audio, AdditionalOperands=curve)
def wander(rate, low, high, seed): return node(("UE", "Lfo Frequency Noise", "Audio"), "Out", Rate=rate, Seed=seed, Min_Value=low, Max_Value=high)
def fade(start, attack, decay): return node(("AD Envelope", "AD Envelope", "Audio"), "Out Envelope", Trigger=start, Attack_Time=attack, Decay_Time=decay, Decay_Curve=.35)
def by_chance(start, low, high): return node(("UE", "RandomFloat", ""), "Value", Next=start, Min=low, Max=high)


def sift(audio, kind, hertz, width=1.0):
    return node(("UE", "Biquad Filter", "Audio"), "Out", 2, **{"In": audio, "Type": kind, "Cutoff Frequency": hertz, "Bandwidth": width})


def mix(*parts):
    """(audio, how loud), up to eight of them."""
    pins = {}
    for i, (audio, gain) in enumerate(parts):
        pins["In %d" % i], pins["Gain %d" % i] = audio, float(gain)
    return node(("AudioMixer", "Audio Mixer (Mono, %d)" % len(parts), ""), "Out", **pins)


volume, reactor, drive = number("Volume", 0.0, .05), number("Reactor", 0.0, .5), number("Drive", 0.0, .15)
vents = number("Air", 1.0, .05)  # only the recorder of single noises switches it off
hiss, hiss_tone = number("Hiss", 0.0, .04), number("HissTone", 800.0, .06)

# the reactors: a hum with its overtones, two of them a little apart, so it beats slowly. Pumps push water in turns
hum = times(mix((sine(49.0), .5), (sine(98.0), .6), (sine(98.6), .5), (sine(147.0), .22), (sine(196.7), .16), (sine(294.0), .05)), reactor)
pumps = times(times(sift(noise(PINK, 11), BAND, 380.0, .8), wander(2.2, .25, 1.0, 12)), reactor)

# a valve: a hard tick, and the pipe behind it
click, click_force = moment("Click"), number("ClickForce", 0.0, 0)
tick = shaped(sift(noise(WHITE, 21), BAND, 2100.0, 1.2), fade(click, .0005, .018))
knock = shaped(mix((sine(by_chance(click, 150.0, 185.0)), .8), (sine(by_chance(click, 400.0, 470.0)), .35)), fade(click, .001, .09))
valve = times(mix((tick, 1.3), (knock, .6)), click_force)

# the hull groans: our own node, Source/MercatorUnreal/Groan.h
creak, creak_force, heavy = moment("Creak"), number("CreakForce", 0.0, 0), number("Heavy", 0.0, 0)
groan = node(("Mercator", "Groan", "Audio"), "Audio", Trigger=creak, Force=creak_force, Heavy=heavy, Press=number("Press", 1.0, 0))


def recording(start, force, file, semitones, quietest=1.0):
    """A recording of Sounds/, as loud as its force or by chance quieter, and never twice at the same pitch."""
    task = unreal.AssetImportTask()
    for key, value in dict(filename=unreal.Paths.project_dir() + "Sounds/" + file + ".wav", destination_path=PATH, destination_name="S_" + file, automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    wave = unreal.load_asset(PATH + "/S_" + file)
    if not wave:
        raise RuntimeError("no recording " + file)
    sound = times(node(("UE", "Wave Player", "Mono"), "Out Mono", Play=start, Wave_Asset=wave, Pitch_Shift=by_chance(start, -semitones, semitones)), force)
    return times(sound, by_chance(start, quietest, 1.0)) if quietest < 1 else sound


def strike(start, force, kind, quietest):
    """Heavy metal that touches the ship, each time at another place: our own node, Source/MercatorUnreal/Strike.h. 0 is a container, 1 the claws of an arm."""
    return times(node(("Mercator", "Strike", "Audio"), "Audio", Trigger=start, Force=force, Kind=kind), by_chance(start, quietest, 1.0))


(tug, tug_force), (box, box_force), (claws, claws_force), (latch, latch_force) = ((moment(n), number(n + "Force", 0.0, 0)) for n in ("Tug", "Box", "Claws", "Latch"))
container = mix((recording(box, box_force, "container", 3.0, .3), LOUD["container recorded"]), (strike(box, box_force, 0, .45), LOUD["container"]))
dock = mix((recording(tug, tug_force, "tug", 1.5), LOUD["tug"]), (container, 1.0), (strike(claws, claws_force, 1, .6), LOUD["claws"]), (recording(latch, latch_force, "latch", 2.0, .6), LOUD["latch"]))

# something hits the ship: a thud, and every length of metal rings for a while
bang, bang_force = moment("Bang"), number("BangForce", 0.0, 0)
thud = shaped(mix((sine(46.0), .8), (sine(92.0), .5), (sift(noise(PINK, 41), LOW, 260.0), 2.0)), fade(bang, .002, .5))
ring = shaped(mix((sine(173.0), .30), (sine(271.0), .24), (sine(438.0), .14), (sine(689.0), .07)), fade(bang, .004, 3.2))
blow = times(mix((thud, 1.0), (ring, .5), (shaped(sift(noise(WHITE, 42), BAND, 1300.0, 1.5), fade(bang, .0005, .05)), .8)), bang_force)

# the hull lets low tones through better: a low-pass on top of the groan raises only its bass. The recordings have theirs already
bass = number("Bass", 1.5)
groan = mix((groan, .7), (times(sift(groan, LOW, 140.0), bass), .06))

sides = []
for side in range(2):
    seed = 100 * (side + 1)
    # air from the vents, always
    air = times(mix((sift(noise(PINK, seed), LOW, 420.0), .8), (sift(noise(PINK, seed + 1), BAND, 900.0, 1.5), .2)), wander(.3, .75, 1.0, seed + 2))
    air = times(air, vents)
    # the main drive: a steady rumble that swells slowly, and the roar above it. Faster changes sound like a fault
    rumble = times(sift(sift(noise(PINK, seed + 3), LOW, 105.0), HIGH, 30.0), wander(.8, .8, 1.0, seed + 4))
    roar = times(sift(noise(PINK, seed + 5), LOW, 230.0), wander(.5, .75, 1.0, seed + 6))
    engine = times(mix((rumble, 6.0), (roar, 3.2), (times(sine(37.0 + side * .4), wander(.6, .8, 1.0, seed + 7)), .2)), drive)
    # gas that streams through the pipes of the thrusters: the nearer, the clearer
    gas = noise(WHITE, seed + 8)
    stream = times(mix((sift(gas, LOW, hiss_tone), .30), (sift(gas, BAND, 240.0, .6), .9)), hiss)
    sides.append((mix((air, LOUD["vents"]), (engine, LOUD["drive"]), (stream, LOUD["gas"])), air, engine, stream))

# the loudspeaker in the cabin, our own node Source/MercatorUnreal/MusicNode.cpp; the files sound like a small loudspeaker already
music = times(node(("Mercator", "Music", "Audio"), "Audio", Trigger=moment("Tune"), From=number("MusicFrom", 0.0, 0)), number("Music", 1.0, 2.0))
# the radio, the same node on another channel: it has no slow beginning. Never into the room: everybody has a microphone at the mouth and hears it in a headset
talk = times(node(("Mercator", "Music", "Audio"), "Audio", Trigger=moment("Speak"), From=number("TalkFrom", 0.0, 0), Channel=1), number("Talk", 1.0))
steady = mix((talk, LOUD["talk"]), (hum, LOUD["reactor"]), (pumps, LOUD["pumps"]), (music, LOUD["music"]))
events = mix((valve, LOUD["valve"]), (groan, LOUD["groan"]), (dock, 1.0), (blow, LOUD["hit"]))
# the room, our own node, Source/MercatorUnreal/ShipRoom.h: what is short gets its whole hall, what goes on for ever only a little, or it would all become mud
_, air, engine, stream = sides[0]
back = node(("Mercator", "Room", "Audio"), ("Left", "Right"), In=mix((events, 1.0), (pumps, LOUD["pumps"] * .5), (air, LOUD["vents"] * .2), (engine, LOUD["drive"] * .1), (stream, LOUD["gas"] * .4), (music, LOUD["music"] * .6)))
room = number("Room", 1.0)
for (own, _, _, _), wet, speaker in zip(sides, back, speakers):
    all_ = times(mix((own, 1.0), (steady, 1.0), (events, .85), (times(wet, room), 1.0)), volume)
    safe = node(("UE", "Limiter", "Audio"), "Audio", Audio=all_, Threshold_dB=-3.0)
    right(b.connect_nodes(safe, speaker), "connect the speakers")

asset, result = EDITOR.build_to_asset(b, "mercator", NAME, PATH)
right(result, "build it")
unreal.EditorAssetLibrary.save_asset(PATH + "/" + NAME, False)
print("SOUND built")
