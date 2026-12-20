"""Export the authored quadruped performances. Run with Blender from the repo root.
Only the four armatures/actions are loaded. Never saves a Blender library.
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
roles = ("Wolf", "Leader", "Boar", "Matriarch")
actions = ("Prowl", "Bound", "Retreat", "Maul", "Snap", "Break", "Stagger")
names = [role + " | X " + action for role in roles for action in actions]
basis = Matrix(((1,0,0),(0,0,1),(0,-1,0)))
with bpy.data.libraries.load(str((source / "Frontier_Motion.blend").resolve()), link=False) as (_, parts):
    parts.armatures = ["Frostfang anatomical skeleton", "Boar • Bones", "Matriarch • Bones"]
    parts.actions = names.copy()

wolf_order = ("root pelvis lumbar thorax neck head jaw ear.L ear.R scapula.L "
              "fore_upper.L fore_lower.L carpus.L fore_toe.L scapula.R fore_upper.R "
              "fore_lower.R carpus.R fore_toe.R tail.01 tail.02 tail.03 thigh.L "
              "tibia.L hock.L hind_toe.L thigh.R tibia.R hock.R hind_toe.R").split()
scene = bpy.context.scene
data = bytearray(struct.pack("<4sIII", b"BMA1", len(roles), len(actions), 7))


def sample(rig, wolf):
    bones = rig.pose.bones

    def rotation(name):
        b = bones[name]
        return (basis @ b.matrix.to_3x3() @ b.bone.matrix_local.to_3x3().inverted()
                @ basis.transposed()).to_quaternion().normalized()

    def displacement(name):
        b = bones[name]
        return basis @ (b.head - b.bone.head_local)

    def at(q, pivot, delta):
        p = pivot + delta - q @ pivot
        return (q.x, q.y, q.z, q.w, *p)

    if wolf:
        return [at(rotation(name), basis @ bones[name].bone.head_local, displacement(name))
                for name in wolf_order]

    # The collection's boar has six skin transforms. Retain a continuous
    # shoulder seam, and map each animated pastern to a rigid leg of length .72.
    spine = rotation("Back")
    origin = Vector((0, .88, 0))
    offset = displacement("Back") * .72
    neck = Vector((0, 1, .45))
    skull = rotation("Skull")
    result = [at(spine, origin, offset),
              at(skull, neck, origin + offset + spine @ (neck - origin) - neck)]
    for end, side in (("fore","R"), ("fore","L"), ("hind","R"), ("hind","L")):
        hoof = displacement(end + "_pastern." + side) * .81
        hip = Vector((.26 if side == "L" else -.26, .8, .5 if end == "fore" else -.5))
        down = Vector((0, -.72, 0))
        base = origin + offset + spine @ (hip - origin) - hip
        direction = down + hoof - base
        limb = down.rotation_difference(direction.normalized())
        # Preserve the authored swing height without scaling the leg.
        base.y += max(-.065, min(.085, direction.y - (limb @ down).y))
        result.append(at(limb, hip, base))
    return result


total = 0
for i, role in enumerate(roles):
    wolf = i < 2
    rig = bpy.data.objects.new("Sample " + role, parts.armatures[max(0, i - 1)])
    scene.collection.objects.link(rig)
    bpy.context.view_layer.update()
    for b in rig.pose.bones:
        b.rotation_mode = 'QUATERNION'
    anim = rig.animation_data_create()
    for j, action in enumerate(actions):
        slot = i * len(actions) + j
        clip = parts.actions[slot]
        spec = catalogue[role][j]
        frames = spec["frames"]
        markers = {m.name: m.frame for m in clip.pose_markers}
        if (clip.name != names[slot] or spec["name"] != clip.name or spec["fps"] != 30
                or spec["loop"] != (j < 3) or tuple(clip.frame_range) != (1, frames)
                or any(markers.get(k) != v for k, v in spec["markers"].items())):
            raise ValueError(clip.name)
        cues = (["Front A","Front B","Hind A","Hind B"] if j < 3 else
                ["Load", "Impact" if j < 5 else "Reaction", "Return"])
        ticks = [markers[k]-1 for k in cues]
        if len(ticks) < 4:
            ticks.append(0)
        data.extend(struct.pack("<8If", i, j, frames, 30 if wolf else 6,
                                *ticks, math.hypot(*spec["travel"])))
        anim.action = clip
        anim.action_slot = clip.slots[0]
        samples = []
        for f in range(1, frames + 1):
            scene.frame_set(f)
            samples.append(sample(rig, wolf))
        if j < 3:
            for a, b in zip(samples[0], samples[-1]):
                if abs(sum(x*y for x,y in zip(a[:4],b[:4]))) < .99999 or math.dist(a[4:], b[4:]) > .001:
                    raise ValueError("Open loop " + clip.name)
            samples[-1] = samples[0]
        for frame in samples:
            for joint in frame:
                data.extend(struct.pack("<7f", *joint))
        total += frames
    print(role, total, flush=True)
    bpy.data.objects.remove(rig, do_unlink=True)
if len(data) > 1024*1024:
    raise ValueError("Unexpected beast bank size")
Path("assets/authored/beasts.motion").write_bytes(data)
print(total, "keys", len(data), "bytes", hashlib.sha256(data).hexdigest())
