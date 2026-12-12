"""Generate the SteamVR action manifest and the Frame default binding."""
import json
from pathlib import Path
import sys

controls = [
    ("move", "left", "thumbstick", "Move"),
    ("cursor", "right", "thumbstick", "Cursor"),
    ("select", "right", "a", "Select"),
    ("chute", "right", "b", "Parachute"),
    ("espresso", "right", "x", "Espresso"),
    ("graffiti", "right", "y", "Graffiti"),
    ("approve", "left", "trigger", "Thumbs Up"),
    ("insult", "right", "trigger", "Flip Off"),
    ("center", "left", "bumper", "Recenter"),
    ("start", "right", "menu", "Play / Pause"),
    ("back", "left", "view", "Back"),
    ("play", "right", "bumper", "Play Selected Level"),
]


def write(folder):
    group = "/actions/game"
    sources, actions = [], []
    labels = {"language_tag": "en_us", group: "For The Awesome"}
    for name, side, control, label in controls:
        path = group + "/in/" + name
        stick = control == "thumbstick"
        labels[path] = label
        actions.append(dict(name=path, type="vector2" if stick else "boolean"))
        sources.append(dict(path=f"/user/hand/{side}/input/{control}",
                            mode="joystick" if stick else "button",
                            inputs={"position" if stick else "click": {"output": path}}))
    filename = "awesome_frame.json"
    default = dict(controller_type="frame_controller", binding_url=filename)
    manifest = dict(action_sets=[dict(name=group, usage="leftright")],
                    actions=actions, default_bindings=[default], localization=[labels])
    binding = dict(controller_type="frame_controller", name="For The Awesome",
                   bindings={group: dict(sources=sources)})
    for path, data in [("awesome_actions.json", manifest), (filename, binding)]:
        (folder / path).write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    write(Path(sys.argv[1]))
