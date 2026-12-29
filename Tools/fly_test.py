"""Presses Play in the open editor, holds "forward" for 3 seconds and checks that the player starts at the right place and flies.

python Tools/fly_test.py      The editor must be open. It uses the connection that Claude uses too (port 8000).
"""
import json
import re
import sys
import time
import urllib.error
import urllib.request

URL = "http://127.0.0.1:8000/mcp"
HEADERS = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream", "MCP-Protocol-Version": "2025-06-18"}
APP = "EditorToolset.EditorAppToolset"
PYTHON = "editor_toolset.toolsets.python_scripting.PythonScriptingTools"
SECONDS = 3

START = """
import time, unreal
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
p = unreal.GameplayStatics.get_player_pawn(w, 0)
s = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.PlayerStart)[0]
first, ahead = p.get_actor_location(), p.get_control_rotation().get_forward_vector()
until = time.time() + %d
def tick(dt):
    try:
        if time.time() < until:
            p.add_movement_input(ahead, 1.0, False)
            return
        moved = p.get_actor_location() - first
        unreal.log_warning("FLYTEST off=%%.1f ahead=%%.1f all=%%.1f" %% ((first - s.get_actor_location()).length() / 100, moved.dot(ahead) / 100, moved.length() / 100))
    except Exception as e:
        unreal.log_warning("FLYTEST failed: %%s" %% e)
    unreal.unregister_slate_post_tick_callback(handle)
handle = unreal.register_slate_post_tick_callback(tick)
""" % SECONDS


def post(method, params=None, number=1):
    body = {"jsonrpc": "2.0", "method": method, "params": params or {}}
    if number:
        body["id"] = number
    try:
        with urllib.request.urlopen(urllib.request.Request(URL, json.dumps(body).encode(), HEADERS), timeout=60) as r:
            if r.headers.get("Mcp-Session-Id"):
                HEADERS["Mcp-Session-Id"] = r.headers["Mcp-Session-Id"]
            text = r.read().decode()
    except urllib.error.HTTPError as e:
        sys.exit("the editor refused: " + e.read().decode()[:500])
    except urllib.error.URLError as e:
        sys.exit("the editor is not open: %s" % e.reason)
    if text.lstrip().startswith(("event:", "data:")):
        text = "".join(line[5:] for line in text.splitlines() if line.startswith("data:"))
    return json.loads(text) if text.strip() else {}


def call(toolset, tool, **arguments):
    result = post("tools/call", {"name": "call_tool", "arguments": {"toolset_name": toolset, "tool_name": tool, "arguments": arguments}}, 2)
    if "error" in result or result["result"].get("isError"):
        sys.exit("%s failed: %s" % (tool, json.dumps(result)[:600]))
    return result["result"]["content"][0].get("text", "")


def main():
    log = "Saved/Logs/MercatorUnreal.log"
    post("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "fly-test", "version": "1"}})
    post("notifications/initialized", number=None)
    if "true" in call(APP, "IsPIERunning"):
        sys.exit("somebody is playing, try again later")
    with open(log, encoding="utf-8", errors="replace") as f:
        f.seek(0, 2)
        call(APP, "StartPIE")
        try:
            call(PYTHON, "execute_python", script={"content": START, "language": "Python"})
            found, text, end = None, "", time.time() + 25
            while not found and time.time() < end:
                time.sleep(.5)
                text += f.read()
                found = re.search(r"FLYTEST (.*)", text)
        finally:
            call(APP, "StopPIE")
    print(found[0] if found else "no answer")
    numbers = re.match(r"off=([-\d.]+) ahead=([-\d.]+) all=([-\d.]+)", found[1]) if found else None
    if not numbers:
        sys.exit("FAILED")
    off, ahead, way = map(float, numbers.groups())
    # 150 m/s for 3 s is 450 m; a slow editor in the background may do less
    good = off < 2 and 150 < ahead < 600 and way - ahead < 5
    print("OK" if good else "FAILED", "- starts %.1f m from the start point, flies %.0f m ahead in %d s" % (off, ahead, SECONDS))
    sys.exit(not good)


main()
