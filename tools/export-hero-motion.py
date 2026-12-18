"""Offline export. Run from the repo with blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python tools/export-hero-motion.py"""
import hashlib
import json
import math
from pathlib import Path
import struct

import bpy
from mathutils import Matrix, Vector

source = Path("assets/authored/motion-atlas-v5")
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
    dst.actions = [f"{role} | V {name}" for role in characters for name in actions]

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
    # Offsets relative to the pinned seam in chest space. Absolute
    # demonstration translation and the torso bend must not be applied twice.
    local = rotation("chest").transposed()
    for k in ("Drape", "Train", "Selvedge"):
        tip = local @ (basis @ bones[k].tail - at("Drape"))
        neutral = basis @ (rig.data.bones[k].tail_local - rig.data.bones["Drape"].head_local)
        values.extend(tip - neutral)
    guard = rotation("atlas.guard").to_quaternion()
    values.extend((guard.x, guard.y, guard.z, guard.w))
    # Measured pull, independent of the bow's orientation in the take.
    values.append((at("atlas.nock") - at("atlas.weapon")).length)
    # Local Blender channels in centimetres: blink, brace and gaze.
    values.extend(100.0*v for v in bones["atlas.lids"].location)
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
data = bytearray(struct.pack("<4sIII", b"HMA5", 4, 16, 51))
total = 0
for role_index, role in enumerate(characters):
    male, female = (catalog["models"][f"{role} • {sex}"] for sex in ("M", "F"))
    if male != female:
        raise ValueError(f"Rig actions differ between bodies for {role}")
    for index, label in enumerate(actions):
        name = f"{role} | V {label}"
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
            if frame == 1:
                first = values
            elif frame == count and meta["loop"]:
                if max(abs(a-b) for a, b in zip(first, values)) > 1e-4:
                    raise ValueError(f"Open loop in {name}")
                values = first
            data.extend(struct.pack("<51f", *values))
            total += 1
        print(name, count, keys)
# Both actions use the same timeline. Keep its cues in the bank so the
# game may play just the raise, rebound or counter on a confirmed event.
duel = source / 'Clash.blend'
with bpy.data.libraries.load(str(duel.resolve()), link=False) as (src, pair):
    pair.armatures = ['Human • v30 + grips.001', 'Breaker • Bones']
    pair.actions = ['Warrior | Pair • Intercept', 'Breaker | Pair • Descend']

def bind(skeleton, action):
    obj = bpy.data.objects.new('Clash sample', skeleton)
    scene.collection.objects.link(obj)
    bpy.context.view_layer.update()
    for bone in obj.pose.bones:
        bone.rotation_mode = 'QUATERNION'
    track = obj.animation_data_create()
    track.action = action
    track.action_slot = action.slots[0]
    return obj

labels = ('Gather', 'Raise', 'Block', 'Rebound', 'Counter', 'Reaction', 'Recover')
cues = [pair.actions[0].pose_markers[k].frame - 1 for k in labels]
frames = int(pair.actions[0].frame_range[1])
for action in pair.actions:
    if tuple(action.frame_range) != (1, frames) or [action.pose_markers[k].frame-1 for k in labels] != cues:
        raise ValueError('Mismatched partner timing')
rig, partner = [bind(arm, act) for arm, act in zip(pair.armatures, pair.actions)]
rest = {b.name: b.matrix_local.to_3x3().transposed() for b in rig.data.bones}
origin = rig.data.bones["pelvis"].head_local.copy()

def opponent():
    # Project the Breaker's motion into the eight channels shared by
    # the native humanoid opponents. Leave the enemy head rig alone.
    bones = partner.pose.bones
    chest = bones['Chest'].matrix.to_3x3()
    bind_chest = partner.data.bones['Chest'].matrix_local.to_3x3()
    turn = basis @ chest @ bind_chest.transposed() @ basis.transposed()
    arms = []
    for side in ('.R', '.L'):
        axis = basis @ (bones['Forearm'+side].head - bones['Arm'+side].head)
        arms.append((turn.transposed() @ axis).normalized())
    return (*turn.to_euler('XZY'), (basis @ bones['Pelvis'].head).y,
            arms[0].z, arms[1].z, -arms[0].x, arms[1].x)

data.extend(struct.pack('<8I', frames, *cues))
for frame in range(1, frames+1):
    scene.frame_set(frame)
    channels = opponent()
    if frame == 1:
        neutral = channels
    delta = [a-b for a,b in zip(channels,neutral)]
    if not all(math.isfinite(v) and abs(v)<2.5 for v in delta):
        raise ValueError('Bad partner curve')
    data.extend(struct.pack('<59f', *sample(), *delta))
print('Paired frames', frames, cues)

if len(data) > 1024 * 1024:
    raise ValueError("Unexpected animation data size")
Path("assets/authored/heroes.motion").write_bytes(data)
print("Exported", total, "samples,", len(data), "bytes,", hashlib.sha256(data).hexdigest())
