"""Presses Play in the open editor, presses keys and checks that the camera of the player moves, zooms and goes back.

python Tools/camera_test.py      The editor must be open. It uses the connection that Claude uses too (port 8000).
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

START = """
import time, unreal
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
p = unreal.GameplayStatics.get_player_pawn(w, 0)
# seconds, key, down
todo = [(1, "W", True), (2, "W", False), (2.2, "MouseScrollUp", True), (2.3, "MouseScrollUp", False), (2.5, "MouseScrollUp", True), (2.6, "MouseScrollUp", False),
        (4, "note", 0), (4.1, "Home", True), (4.2, "Home", False), (4.6, "note", 0)]
begin, notes = time.time(), [p.where()]
def tick(dt):
    try:
        while todo and time.time() - begin > todo[0][0]:
            _, key, down = todo.pop(0)
            if key == "note":
                notes.append(p.where())
            else:
                p.press_key(key, down)
                return
        if todo:
            return
        a, b, c = notes
        way = lambda q: ((q.x - a.x) ** 2 + (q.y - a.y) ** 2) ** .5 / 100
        unreal.log_warning("CAMERATEST moved=%.1f zoom=%.3f back=%.1f" % (way(b), a.w / b.w, way(c) + abs(c.w - a.w) / 100))
    except Exception as e:
        unreal.log_warning("CAMERATEST failed: %s" % e)
    unreal.unregister_slate_post_tick_callback(handle)
handle = unreal.register_slate_post_tick_callback(tick)
"""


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
    post("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "camera-test", "version": "1"}})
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
                found = re.search(r"CAMERATEST (.*)", text)
        finally:
            call(APP, "StopPIE")
    print(found[0] if found else "no answer")
    numbers = re.match(r"moved=([-\d.]+) zoom=([-\d.]+) back=([-\d.]+)", found[1]) if found else None
    if not numbers:
        sys.exit("FAILED")
    moved, zoom, back = map(float, numbers.groups())
    # one second of W from 1100 m away is 770 m; zooming towards the mouse may add some
    good = 200 < moved < 1500 and abs(zoom - 1.44) < .02 and back < 1
    print("OK" if good else "FAILED", "- W moves %.0f m, two clicks of the wheel zoom %.2f times, Home is %.1f m off" % (moved, zoom, back))
    sys.exit(not good)


main()
