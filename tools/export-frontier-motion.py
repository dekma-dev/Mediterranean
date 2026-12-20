"""Run from the repository root with Blender in background, auto-exec disabled.
Sample only the named in-place actions. No source or demo scene is saved.
"""
import hashlib
import json
import math
import struct
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

source = Path("assets/authored/motion-atlas-v5")
catalogue = json.loads((source / "frontier.json").read_text(encoding="utf-8"))["models"]
roles = ("Raider", "Captain", "Reaver", "Hunter", "Breaker", "Overlord", "Warden", "Regent")
moves = ("Walk", "Run", "Back", "Left", "Right", "Ward", "Strike", "Riposte", "Flinch", "Slip L", "Slip R")
basis = Matrix(((1, 0, 0), (0, 0, 1), (0, -1, 0)))
names = [f"{role} | X {move}" for role in roles for move in moves]
with bpy.data.libraries.load(str((source / "Frontier_Motion.blend").resolve()), link=False) as (_, parts):
    parts.armatures = [role + " • Bones" for role in roles]
    parts.actions = names.copy()

scene = bpy.context.scene
data = bytearray(struct.pack("<4sIII", b"FMA1", len(roles), len(moves), 27))
total = 0


def measure(rig):
    bones = rig.pose.bones
    rest = rig.data.bones

    def offset(name):
        return basis @ (bones[name].head - rest[name].head_local)

    def axis(name):
        bone = bones[name]
        return (basis @ (bone.tail - bone.head)).normalized()

    def rotation(name):
        return basis @ bones[name].matrix.to_3x3() @ rest[name].matrix_local.to_3x3().transposed() @ basis.transposed()

    # Normalise leg displacement by the source hip height. Arm directions are
    # absolute in actor space, independent of the source character's size.
    scale = rest["Pelvis"].head_local.z
    frame = [* (offset("Pelvis") / scale), *rotation("Chest").to_euler('ZXY')]
    for side in (".L", ".R"):
        frame.extend((*axis("Arm"+side), *axis("Forearm"+side), *(offset("Foot"+side)/scale)))
    frame.extend((rotation("Hand.R") @ Vector((0, 1, 0))).normalized())
    if not all(math.isfinite(value) and abs(value) <= 3.15 for value in frame):
        raise ValueError("Invalid movement sample")
    return frame


for style, role in enumerate(roles):
    rig = bpy.data.objects.new("Extract " + role, parts.armatures[style])
    scene.collection.objects.link(rig)
    bpy.context.view_layer.update()
    for b in rig.pose.bones:
        b.rotation_mode = 'QUATERNION'
    anim = rig.animation_data_create()
    for index, move in enumerate(moves):
        slot = style*len(moves)+index
        action = parts.actions[slot]
        item = catalogue[role][index]
        count = item["frames"]
        marks = {m.name: m.frame for m in action.pose_markers}
        if (action.name != names[slot] or item["name"] != action.name or item["fps"] != 30 or
                bool(item["loop"]) != (index < 5) or tuple(action.frame_range) != (1, count) or
                any(marks.get(k) != v for k, v in item["markers"].items())):
            raise ValueError(f"Check catalogue and markers for {action.name}: {marks}")
        if index < 5:
            cues = ("Plant +X", "Plant -X", "Lift A", "Lift B")
        elif move in ("Strike", "Riposte"):
            cues = ("Plant" if move == "Strike" else "Cover", "Wind", "Impact", "Settle")
        else:
            cues = ({"Ward": "Cover", "Flinch": "Hit"}.get(move, "Clear"), "Settle")
        ticks = [marks[k]-1 for k in cues]
        ticks.extend([0]*(4-len(ticks)))
        travel = math.hypot(*item["travel"]) if index < 5 else 0
        data.extend(struct.pack("<7If", style, index, count, *ticks, travel))
        anim.action = action
        anim.action_slot = action.slots[0]
        frames = []
        for f in range(1, count+1):
            scene.frame_set(f)
            frames.append(measure(rig))
        if index < 5:
            if max(abs(a-b) for a, b in zip(frames[0], frames[-1])) > .001:
                raise ValueError(f"Open loop: {action.name}")
            frames[-1] = frames[0]
        for frame in frames:
            data.extend(struct.pack("<27f", *frame))
        total += count
    print(role, total, flush=True)
    bpy.data.objects.remove(rig, do_unlink=True)
if len(data) > 1024*1024:
    raise ValueError("Frontier bank budget")
Path("assets/authored/frontier.motion").write_bytes(data)
print("Exported", total, "keys", len(data), "bytes", hashlib.sha256(data).hexdigest())
