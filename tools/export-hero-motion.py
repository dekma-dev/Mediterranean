"""Offline export. Run from the repo with blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python tools/export-hero-motion.py"""
import hashlib
import json
import math
from pathlib import Path
import struct

import bpy
from mathutils import Matrix, Vector

source = Path("assets/authored/motion-atlas-v2")
scene_file = source / "Heroes_Motion.blend"
catalog = json.loads((source / "heroes.json").read_text(encoding="utf-8"))
characters = ("Warrior", "Scout", "Mage", "Priest")
actions = ("Idle", "Walk", "Run", "Back", "Rush Back", "Walk Left", "Walk Right",
           "Left", "Right", "Jump", "Evade L", "Evade R", "Attack", "Power", "Ward", "Stagger")
# Change basis in armature space once. Demo instances, NLA transitions and
# their scale do not belong in a retargetable in-place clip.
basis = Matrix(((1, 0, 0), (0, 0, 1), (0, -1, 0)))
with bpy.data.libraries.load(str(scene_file.resolve()), link=False) as (src, dst):
    dst.armatures = ["Human • v30 + grips"]
    dst.actions = [f"{role} | II {name}" for role in characters for name in actions]

rig = bpy.data.objects.new("Export", dst.armatures[0])
scene = bpy.context.scene
scene.collection.objects.link(rig)
bpy.context.view_layer.update()
for bone in rig.pose.bones:
    bone.rotation_mode = 'QUATERNION'
anim = rig.animation_data_create()
rest = {b.name: b.matrix_local.to_3x3().transposed() for b in rig.data.bones}
origin = rig.data.bones["pelvis"].head_local.copy()


def sample():
    bones = rig.pose.bones

    def at(name):
        return basis @ bones[name].head

    def rotation(name):
        return basis @ bones[name].matrix.to_3x3() @ rest[name] @ basis.transposed()

    def angles(name):
        return tuple(rotation(name).to_euler('XZY'))

    shift = at("pelvis") - basis @ origin
    head = (rotation("chest").transposed() @ rotation("head")).to_euler('XZY')
    values = [*shift, *angles("pelvis"), *angles("chest"), *head]
    for side in (".R", ".L"):
        shoulder = at("upper_arm" + side)
        grip = at("atlas.weapon" if side == ".L" else "hand.R")
        elbow = at("forearm" + side) - shoulder
        foot = at("foot" + side)
        values.extend([*(grip - shoulder), *elbow.normalized(), *foot])
    q = rotation("atlas.weapon").to_quaternion()
    values.extend((q.x, q.y, q.z, q.w))
    if not all(math.isfinite(v) and abs(v) <= 3.2 for v in values):
        raise ValueError("Non-finite or unbounded channel")
    return values


def landmarks(index, markers):
    if index == 0:
        names = ["Turn"]
    elif index <= 8:
        names = ["Plant -X", "Plant +X"]
    elif index == 9:
        names = ["Takeoff", "Apex", "Land"]
    elif index in (12, 13):
        names = ["Aim" if "Aim" in markers else "Wind", "Impact", "Settle"]
    else:
        names = ["React", "Hold", "Reset"]
    return ([markers[n] - 1 for n in names] + [0, 0])[:3]


with scene_file.open('rb') as handle:
    print("Source SHA256", hashlib.file_digest(handle, 'sha256').hexdigest())
data = bytearray(struct.pack("<4sIII", b"HMA2", 4, 16, 34))
total = 0
for role_index, role in enumerate(characters):
    male, female = (catalog["models"][f"{role} • {sex}"] for sex in ("M", "F"))
    if male != female:
        raise ValueError(f"Rig actions differ between bodies for {role}")
    for index, label in enumerate(actions):
        name = f"{role} | II {label}"
        meta = next(row for row in male if row["name"] == name)
        count = meta["frames"]
        action = bpy.data.actions[name]
        if meta["fps"] != 30 or tuple(action.frame_range) != (1, count) or len(action.slots) != 1:
            raise ValueError(f"Unexpected timing or action binding in {name}")
        anim.action = action
        anim.action_slot = action.slots[0]
        keys = landmarks(index, meta["markers"])
        data.extend(struct.pack("<7I", role_index, index, count, int(meta["loop"]), *keys))
        # Keep the closure sample as the right endpoint of the last interval.
        for frame in range(1, count + 1):
            scene.frame_set(frame)
            values = sample()
            data.extend(struct.pack("<34f", *values))
            total += 1
        print(name, count, keys)
if len(data) > 1024 * 1024:
    raise ValueError("Unexpected animation data size")
Path("assets/authored/heroes.motion").write_bytes(data)
print("Exported", total, "samples,", len(data), "bytes,", hashlib.sha256(data).hexdigest())
