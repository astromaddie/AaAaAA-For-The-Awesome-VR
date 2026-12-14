"""Check the generated SteamVR files against the Frame's physical layout."""
import json
from pathlib import Path
import tempfile

import bindings


with tempfile.TemporaryDirectory() as work:
    folder = Path(work)
    bindings.write(folder)
    manifest = json.loads((folder / "awesome_actions.json").read_text())
    default = manifest["default_bindings"][0]
    profile = json.loads((folder / default["binding_url"]).read_text())

assert default["controller_type"] == profile["controller_type"] == "frame_controller"
group = "/actions/game"
table = profile["bindings"][group]
expected = {
    "left": {"thumbstick": "move", "trigger": "approve", "view": "back"},
    "right": {"thumbstick": "cursor", "a": "select", "b": "chute", "x": "espresso",
              "y": "graffiti", "trigger": "insult", "menu": "start", "bumper": "play"},
}
actions = {}
sources = {s["path"]: s for s in table["sources"]}
assert len(sources) == len(table["sources"])
for hand, buttons in expected.items():
    for button, name in buttons.items():
        source = sources.pop(f"/user/hand/{hand}/input/{button}")
        stick = button == "thumbstick"
        path = group + "/in/" + name
        actions[path] = "vector2" if stick else "boolean"
        assert source["mode"] == ("joystick" if stick else "button")
        assert source["inputs"] == {"position" if stick else "click": {"output": path}}
    actions[group + "/out/" + hand] = "vibration"
assert not sources
assert table["haptics"] == [
    dict(path=f"/user/hand/{hand}/output/haptic", output=group + "/out/" + hand)
    for hand in expected
]
actions[group + "/in/aim"] = "pose"
assert table["poses"] == [dict(path="/user/hand/right/pose/openxr_aim", output=group + "/in/aim")]
assert len(manifest["actions"]) == len(actions)
assert {a["name"]: a["type"] for a in manifest["actions"]} == actions
for labels in manifest["localization"]:
    assert len({labels[path] for path in actions}) == len(actions)
print("Frame paths, action types and unique labels passed")
