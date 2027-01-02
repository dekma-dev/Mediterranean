# Mediterranean Roadmap

## 0.1.99 — Geometry storage and loading

R1 now covers [graphics startup and queue waits](START_AND_DEBUG.md#graphics-startup-and-queue-waits). Load ready texture layers while preparing geometry. Keep the two-packet staging limit, the existing detail levels and the original triangle order in colour passes. Report both index savings and boundary vertex costs.

Next, repeat the paired scenes and the province route on integrated graphics. Check groups of close enemies as well as isolated models. Compare frame-time tails and graphics memory with identical camera and scene state. For exceptionally slow launches, measure process creation separately and correlate file activity with the startup phases. Test the visible roster and audio on a quiet desktop.

Track deadline lateness alongside the worst intervals. Recheck the Iron Court approach around (62.57, −80.59), where one 46.27 ms interval included only 1.93 ms of measured tick work. Keep the current timestamps for queue submissions so a long host wake can be distinguished from slow geometry or shadows.

## 0.1.98 — First world image

R1 now covers [the first view after choosing a hero](START_AND_DEBUG.md#first-view-after-choosing-a-hero). The Chronicles screen prepares the province shadows. Entry shows the actual saved hero and HUD once the submitted image is ready. The world clock and input restart after that handoff. Device recovery follows the same path.

Next, correlate stalls during travel with the GPU submission that freed the blocked queue slot. In a two-frame queue this can be an older image than the one associated with the latest input. Repeat on a quiet foreground desktop and on integrated graphics. Check full startup time, focus changes and audio at the transition as well as the first interactive intervals.

Also time initialization before the roster. One hidden process took about 164 s to reach the roster fixture while another build was linking on D. Five repeats took roughly 3 s each. Separate process launch, mapped resource reads, texture preparation, device uploads and terrain preparation on a cold and a warm file cache.

## 0.1.97 — Iskra leads the way

[Follow Iskra](START_AND_DEBUG.md#follow-iskra) connects the Greyfield rescue to everyday travel. The map sends a short walking direction to the companion, who waits at corners and leaves fading tracks. The player keeps full movement control. Combat and discovered loot interrupt guidance. The street test checks both actor clearances against the same buildings.

Next for R6, watch a player mark the road beyond a cottage, follow the tracks and collect a drop without coaching. Check the look back and the return to heel in a crowded market and on the farm road. For R1, compare [worker and frame windows](START_AND_DEBUG.md#audio-and-background-cpu) in a foreground session, including the first view after choosing a hero. Distinguish the time spent waiting for GPU capacity from CPU work and route setup.

The repeat route no longer stalls when the test changes destinations. Investigate cold rendering separately. In the latest hidden run the second frame spent 44.57 ms of its 61.63 ms interval waiting for GPU capacity. Check shader and terrain preparation on entry before changing normal frame pacing.

## 0.1.96 — Background audio and worker CPU peaks

The sound engine pauses inaudible music and ambience, preserves playback positions and stops mixing after both volume controls fade to zero. The [session and mixer checks](START_AND_DEBUG.md#audio-and-background-cpu) distinguish overall worker CPU time from XAudio2 processing peaks. They cover character selection, travel, combat, mute and recovery. Normal gameplay does not collect the extra counters.

Next, compare the busiest worker interval with the worst frame on a longer foreground session. Repeat the same route on integrated graphics and a second audio endpoint. Check audible transitions at region boundaries, the first combat cue after unmuting and the return to character selection.

## 0.1.94 — Driver worker spikes during movement and combat

The [worker CPU comparison](START_AND_DEBUG.md#driver-worker-cpu-time) traced the intermittent spikes from 0.1.93 to threads starting in the NVIDIA Direct3D driver. The renderer now requests restricted internal threading on NVIDIA hardware, including after device recovery. Other adapters keep their existing policy. The HUD has a dedicated shader pair and no longer needs world constants.

Next, repeat the route to (53, 100) and the combat orbit with no concurrent builds. Investigate time waiting for the GPU separately from main-thread work, especially for frames above 16.67 ms. Measure interactive play with audio enabled on integrated graphics and a second NVIDIA generation. Check the actual adapter and creation flags on hybrid laptops before extending this policy.

## 0.1.93 — Scenery visibility and rigid rendering

The renderer now filters immutable scenery before copying it into the frame queue. It reuses exact camera and shadow tests when the corresponding projections stay unchanged. Separate rigid shaders handle geometry that cannot deform. Mixed batches retain animation. The [scenery checks](START_AND_DEBUG.md#scenery-rendering) isolate CPU preparation and GPU time on the same views.

Next, identify which background threads occasionally spike during walking and combat. Repeat the route and the full scenery comparison on integrated graphics. Check the first camera turn after loading, near shadows at the edges of the woods and the cost of combat with the equipment panel open.

## 0.1.92 — Character rendering and mesh preparation

Armour subdivision now counts shared edges before allocating the final streams. Skinned vertices reference shared full-precision weights, and hands and bodies bypass the deformation code for unskinned attachments. The [character rendering checks](START_AND_DEBUG.md#character-rendering-and-memory) cover memory, combat, portraits and cross-region movement.

Next, repeat the combat and equipment tests on integrated graphics. Check the cost of the weight lookup on shared memory and profile the first visible frame after character selection separately from steady movement.

## 0.1.91 — Province lighting and mesh loading

The two-metre cloud lighting grid now covers the outer roads and wooded hills. The renderer reserves the upload streams for the current collection. The [lighting comparison](START_AND_DEBUG.md#province-lighting) measures the old and extended footprints in the same scene, including the Mirestead turn.

Next, repeat the northwest trip with a live save in a foreground window on a lower-end GPU. Check the first two frames separately from sustained movement. Keep the two-metre spacing and the analytic lighting reference when expanding the world.

## 0.1.90 — Iskra in chains

The [rescue](START_AND_DEBUG.md#iskra-in-chains) branches off the first Greyfield trophy. A melee hero can cover the wolf while a caster can interrupt from a distance. Either hero can switch tactics between shots. A successful rescue adds a travelling companion who finds missed drops and can stay by the orchard fire.

Next for R6, run the [first rescue check](tests/manual-smoke.md#iskra-in-chains-0190) with a new player. Observe which cue prompts the first interception, whether the player understands the difference between release and impact, and how they discover the first drop. Check wolf movement through crowded streets before extending companion behaviour to other jobs.

## 0.1.89 — Storm hunt

The [second hunt](START_AND_DEBUG.md#storm-hunt) brings the jump from the bell trials into Greyfield. The player can line up a charge, run into the shelter of the next intact barricade and stay there to bait the next charge. Losing that shelter changes the final exchange. The crest reaches a warrior beside the beast before it reaches a mage near the fence. Survival depends on where the hero stands when the wave passes.

Next for R6, compare the [first ordinary hunt](tests/manual-smoke.md#the-iron-tusker-0188) and the [first storm](tests/manual-smoke.md#storm-hunt-0189) without explaining the markers. Watch whether the player spots the next blue pad, recognises the last jump cue and finds the trophy after a return to camp. Compare the cue with the foot contact at low camera pitch. Keep the current class balance, level cap and camp supplies during these checks.

## 0.1.88 — The Iron Tusker

R6 now has a [field hunt](START_AND_DEBUG.md#the-iron-tusker) within walking distance of the first orchard fire. A warrior must close after a crash. A mage can keep casting from outside the stomp. Both have to read the ground and step across a locked charge. The orchard return gives the bread route a practical use after a defeat.

Next, use the [first attempt checklist](tests/manual-smoke.md#the-iron-tusker-0188) to see whether players can identify the second intact stake, distinguish the jump warning from the dodge and find the return coach after the grain delivery. Keep the existing supply limit and eight camps until the wider route has also been played without coaching.

## 0.1.87 — Trail bread and return fires

[The baker's follow-up](START_AND_DEBUG.md#trail-bread-and-return-fires) makes both oven choices useful on long trips. The player times three strokes at the stove, marks a clearing on F8 and lights a fire in person. A loaf buys a return to that camp after a defeat. The player can always return to Dawnwatch for free.

R6 still needs an [uncoached run](tests/manual-smoke.md#trail-bread-and-return-fires-0187) from Iva's first lamp through the first defeat away from town. Record where players go after the last delivery, whether they recognise the backwards pass and whether the recovery screen makes the price clear. Use those observations before changing the supply limit or the number of camps.

## 0.1.86 — The grain cart

R6 now links [the trip back from Greyfield](START_AND_DEBUG.md#the-grain-cart) to Iva's three defences and the south gate. A wound affects the throw at that particular stop. The road signs and F8 report preserve the outcome at the pass. The player chooses which settlement benefits from the delivery and opens a permanent route to the farm.

The [first-player check](tests/manual-smoke.md#the-grain-cart-0186) remains open. Compare a new hero with a veteran who has cleared the pass. Observe whether players can read the return order, recover from a spill and predict the effect of their choice before they click. Both ovens now offer the follow-up so either choice can be tested.

## 0.1.85 — Lights on the farm road

[Iva's escort](START_AND_DEBUG.md#lights-on-the-farm-road) brings the floor decision from Storm bell to the road out of Dawnwatch. A player can protect a travelling ally without entering a trial, recover after a missed defence and see the consequences at the south gate. The lit posts, individual wounds, payment and one-use signal survive a return to the campaign.

The [first-player check](tests/manual-smoke.md#lights-on-the-farm-road-0185) is open. Compare a fresh player with one who knows the bell. Watch whether they stay on the seal through impact and whether they understand the second alarm without an explanation.

The farm and watch follow-up is implemented in 0.1.86. The original gate result and one-time payment survive either job order.

## 0.1.84 — Storm bell

[Storm bell](START_AND_DEBUG.md#storm-bell) carries the moving warning, ring position and counter timing into a scored fight. A rehearsal is open to a new character. Winning The Last Peal unlocks the personal record. The telegraph shows the final strike independently of the moving blades. The counter display uses the committed hit time, including projectile travel.

The [first-player check](tests/manual-smoke.md#storm-bell-0184) is still open. Record whether players leave the red strip or chase the rotating gold line, when they cross the circle and how they explain a projectile lost to the returning ward. Compare a melee hero with a caster at low camera pitch. Keep ore, rune and class balance stable pending actual player observations.

Next for R6, bring one of these decisions into a campaign encounter on the existing map. Give the player a reason to move before the attack, a visible consequence for an ally and a way to recover from a failed defence. Verify both outcomes through save and reload. Keep trial records optional for the campaign.

## 0.1.83 — Crossed bells

[Crossed bells](START_AND_DEBUG.md#crossed-bells) lets a new hero fight Kair over three health thresholds. The lesson results now lead directly into that duel or the unlocked Last Peal. The first Fight pace exchange and the first double toll in each fight can be compared in the same session. Review shows the safe gap, jump and counter timing for the recorded pattern.

Next, run the [blind transfer check](tests/manual-smoke.md#crossed-bells-0183) with a new player and a veteran. Note whether players distinguish a second lane from a mistimed jump and recognise how the shrinking window affects a slow projectile. Test the six-spoke lock under a low camera with a large spell already in flight. Use those observations to decide which cues to retain in a scored encounter. Keep the current ore, rune and class rules intact.

## 0.1.82 — Kair's cadence

The [three exchanges](START_AND_DEBUG.md#kairs-cadence) isolate the final duel's double toll and add a timed counterattack. A new hero can practise before unlocking the duels. The first tempo teaches the sidestep. Fight pace matches the scored release. Rapid shortens the window to test whether the player can repeat the sequence. The scored duel shares the two clearance checks. The chime, foot cues and timed counter are specific to practice.

Next, use the [blind play check](tests/manual-smoke.md#kairs-cadence-0182). Compare the first attempt at fight pace with the first scored Kair opening. Check whether the second chime causes an early jump, whether a low camera hides the exit and whether melee and ranged players understand when a strike counts. Keep the recorded margins separate from human observations. Leave ore, runes and class balance unchanged.

## 0.1.81 — The Last Peal

The [three duels](START_AND_DEBUG.md#the-last-peal) turn the last practice goal into a scored run. Roan tests evasion, Varg tests jump timing and Kair combines two threats on a single beat. His beam and the floor strike have separate checks. Each opening has a first-try seal. A mistake leaves a chance to recover and finish the run.

The results table connects each opponent to the opening in the battle review. It follows a successful exercise without the trail into the next scored fight. A missed prism in the Night Choir now shows the closest surviving socket and the minimum angle needed to hit it.

Next, run the [play check](tests/manual-smoke.md#the-last-peal-0181) with players who have never seen the double toll. Record whether they leave the beam early, jump at lock or wait for the floor strike. Check the timing from a low camera, in a small window and under heavy combat effects. Use those observations to decide whether the countdown needs a second cue. Keep ore and rune balance stable.

## 0.1.80 — Play a warning again

[Moment practice](START_AND_DEBUG.md#practise-a-moment) connects the review to the fight. Choose a contact, take control from its original warning and see whether a different action works. Review either side of a build comparison, chain the recorded mistakes with E and repeat without the route overlay. The campaign keeps the outcome of the scored run.

The design references are the repeatable role challenges in [Blizzard's Proving Grounds](https://worldofwarcraft.blizzard.com/en-us/news/24264421) and the successive enemy waves in [Arena of Heroes](https://allods.ru/about.php?show=heroes_arena). The individual exercises here come from the player's own local fight.

The next [play check](tests/manual-smoke.md#practise-a-moment-0180) measures what carries over into an unassisted fight. Ask a player to avoid Roan, jump Varg's wave and leave Kair's return beam. Compare the first contact, the first clean retry without a trail and the next scored attempt. Keep shielded contacts separate from dodges. Check whether someone who missed the crystal without taking damage corrects their aim. Leave the rune balance unchanged until that comparison includes actual player runs.

## 0.1.79 — Battle review

The [review controls](START_AND_DEBUG.md#review-a-trial) let players inspect a completed bell fight or Choir lesson and replay the lead-in to a mistake. The two builds share a stage comparison. The recorded attacks, losses, shields, mechanical errors and potion counts come from the played fight. Returning to the result keeps the real attempt and equipped side intact.

The [reverse-order trials](progress.md#0179--battle-review-2026-12-29) reproduce the Mage difference in both orders. The first practical question for the [next session](tests/manual-smoke.md#battle-review-0179) is whether a player can explain the first hit, replay its warning and avoid that attack on the next attempt. Try Roan during Skyfall and the return beam in the Choir. Check whether the player recognises a mechanic failure that costs no health. Keep rune numbers unchanged until a human run separates invocation timing and Duet from passive absorption.

## 0.1.78 — Combat and town readability

The [December visual audit](revisor_resume/2026-12-29-visual-audit.md) identified six issues around damage boundaries, HUD placement, map lettering, equipment, the market and the pine visibility test. The [play checks](tests/manual-smoke.md#combat-and-town-readability-0178) cover the fixes at the original viewpoints.

For the next player session, ask someone to leave Roan's strike during Skyfall without reading the countdown, find the quartermaster without labels and place a pin beside the northern road. Record the first wrong turn or missed boundary. Repeat the existing paired trial plan before adjusting rune balance.

## 0.1.77 — The proving forge

[Paired trials](START_AND_DEBUG.md#compare-two-loadouts) let a player try two sets of tempers and runes against the same enemies. The campaign keeps its original equipment and resources. A stage clock and the final comparison separate time spent on the encounter mechanics, health lost, armour reduction, total shield absorption and the rune's share. All four regular trial fights now have keyboard entry.

The [first paired runs](progress.md#0177--the-proving-forge-2026-12-29) found a large difference in the health lost by a Mage using Watch chime with three Fortitude pieces. The result includes earlier kills and interruptions. Before changing the rune, have players repeat the same encounter in reverse order, then compare three Fortitude pieces with an offensive temper at the same rank. Record missed mechanics, potion use and whether the player earned a Duet. Test whether a new player can start Copper, switch to the Choir and read the checkpoint lead without consulting the manual.

## 0.1.76 — Night Choir rehearsals

[Three playable lessons](START_AND_DEBUG.md#rehearse-one-mechanic) let the player practise a shared invocation, crystal alignment and the three Echo lanes before winning Copper. Each lesson uses the actual arena and combat rules. In the full trial the result now distinguishes the invocation forecast from the contacts that actually landed. Practice aids and equipment loans stay inside the rehearsal.

Next, observe a first-time player entering by keyboard, then have them repeat the scored fight without ground markers. Check whether they recognise a two-target opportunity, wait for the lock and anticipate the next Echo. Compare melee and ranged builds with three Fortitude pieces before tuning shields or rewards. The performance reports now include local and non-local graphics memory snapshots for the pending integrated-GPU comparison.

## 0.1.75 — Lower memory use and fewer redundant world draws

The renderer releases decoded body, hand and outfit data during device setup. Rigid scenery gets a tighter visibility test after the initial sphere check. The wide shadow pass can omit live casters covered by the central detail layer, with a full-depth fallback for steep views. See [performance checks](START_AND_DEBUG.md#choosing-a-gameplay-frame-limit) and the measurements in [progress.md](progress.md).

Next, measure foreground travel and combat on a PC with integrated graphics and shared memory. Record resident memory, commit, local and shared GPU allocation, slow frames and the cost of opaque shading in populated areas. Compare the two highest-cost views with identical assets and camera paths. Keep the frame cap, resolution, mesh detail and shadow settings fixed during each comparison.

## 0.1.74 — Frame delivery and geometry memory

The D3D11 client now prefers flip presentation. [Gameplay frame limits](START_AND_DEBUG.md#choosing-a-gameplay-frame-limit) are adjustable per run. Static scenery and terrain weights are prepared during loading. Index and joint streams use narrower storage without reducing mesh detail. The camera can reject live shadow draws whose projected bounds miss every visible receiver.

Next, measure the same province route on integrated graphics and in a foreground session at 60 and 120 Hz. Record the actual refresh rate, interval tails, graphics memory budget and process memory separately. Compare the heaviest opaque passes in Mirestead and Customs Anchorage against the measured frame budget before changing material shaders. Keep camera coverage, animation timing and model detail fixed for these comparisons.

## 0.1.73 — Night Choir

[Night Choir](START_AND_DEBUG.md#night-choir) opens a second path after Copper. This two-act fight tests whether the player can set up a shared rune hit, redirect a tracking attack, and keep fighting once the safe space changes. A clean break builds a barrier for the last exchange. All three invocations can earn the optional Duet. The hero retains the record and ore across returns to the campaign.

The local `pve_raid.mp4` frames at 96 and 104 seconds informed the space between the combatants, the energy line and the side tracker. The [Allods combat guide](https://allods.my.games/en/game/game-guide/basics) describes selecting targets with the mouse or Tab and checking ability range. Both input paths work in the new fight. Holding V shows the existing hover forecast without spending the rune. The counter on T is a prediction. Only actual hits count.

Next playtest with a player who has never entered the foundry. Check whether the animated diagram teaches the difference between aiming and dodging, whether the first Echo is readable during an enemy windup, and whether a player understands why a late cast missed a Duet. Compare ranged and melee runs with three Fortitude items before changing the reward or damage values.

## 0.1.72 — Rune invocations

[Active runes](START_AND_DEBUG.md#rune-invocations) now give the player a decision after a successful combat sequence. Spend a short-lived charge on a delayed ground strike, a three-hit lightning chain or a stationary healing field. Hover the new T button to inspect the predicted area or the first lightning jump. Placement and timing matter in both the campaign and the foundry.

The local `pve_loc2.mp4` contact sheet at 3–12 seconds guided the separation of the caster, target flash and ongoing ground effect. The first native capture showed fire across an enemy attack sector. Lower, uneven jets now leave more of that warning visible. The combat timing section in [RPG development research](docs/rpg-development-research.md) informed the separate commitment and impact checks.

The trial report counts primary hits absorbed by objective shields and seconds of enemy exposure. The next playtest should compare immediate use with waiting for a second enemy to enter range. Include players using only the keyboard. Check the visibility of the next Vigil beat and hostile ground warnings together before increasing effect intensity. Run paired trials with three Fortitude items before adjusting Watch chime.

## 0.1.71 — Foundry runes

[Foundry runes](START_AND_DEBUG.md#foundry-runes) bring the trial rewards back into ordinary fights. A single character slot gives a choice between alternating attacks, changing position or target, and returning absorbed damage. Compare one loadout with and without the rune using the breakdown after a trial.

The [Allods artifact guide](https://allods.ru/about.php?show=artefacts) and [Blizzard's Siren Isle overview](https://worldofwarcraft.blizzard.com/en-us/news/24165119) informed the progression and free selection of powers. The three rune rules and their artwork are original. The local contact sheet for `pve_loc2.mp4` at 3, 6, 9 and 12 seconds informed the separation of light around the hero from the brighter contact at the target.

Next, compare new players following the hotbar cues with experienced players deliberately moving to trigger Stormstep. Track attacks spent on an intact shield and exposure uptime separately from the direct damage on the result card. Check whether Watch chime is too forgiving with three Fortitude items before changing rank scaling.

## 0.1.70 — The Bellfounder's Trial

[The solo trial](START_AND_DEBUG.md#the-bellfounders-trial) puts the campaign equipment and forge choices to work. Test three skills in sequence, switching targets, placing a blast and timing a jump followed by a defensive move. Keep earned records per character. First clears grant enough ore for a first upgrade and later replays reward mastery through personal times.

Design references include [Allods' Trial of Blood](https://allods.ru/about.php?show=blood) for linked foes and [WoW Proving Grounds](https://worldofwarcraft.blizzard.com/en-us/news/10788364/54-patch-notes-siege-of-orgrimmar) for repeatable solo challenges. Sampled local raid frames from `pve_raid.mp4` around 0, 24 and 64 seconds informed the bright edges, floor warnings and separation from unit frames. The foundry, attacks and timings are original.

Next, compare first attempts and repeat clears on ranged and melee characters. Watch when players switch brothers, whether they understand the blast lock and how often they miss the wave near the centre. Compare Fortitude against damage tempers on Iron before changing the timers or rewards.

## 0.1.69 — Frontier forge

The [forge](START_AND_DEBUG.md#frontier-forge) adds an upgrade path to all 29 pieces. A favourite weapon or earlier set can follow the character to orange. Earn ore through first searches, hunting and campaign progress. Review the time to blue on a fresh hero and compare a fully upgraded early set against the coastal rewards. Check whether three Fortitude pieces trivialize low-damage packs before adjusting the cap.

## 0.1.68 — Equipment progression

[Equipment and trophies](START_AND_DEBUG.md#equipment-and-trophies) now cover all ten slots and six quality grades. Explore how quickly a first character finds an upgrade, how often a player breaks an active set, and whether the three-piece combinations compete with the orange pair. Keep a path through hunting as well as the frontier and coastal campaigns. Revisit weapon and armour silhouettes separately with the asset author. The current pass uses existing class weapons and slot art.

## 0.1.67 — The Tide Ledger

[The Tide Ledger](START_AND_DEBUG.md#the-tide-ledger) follows the capture of Korda. The warning and decoy routes lead to different evidence. Both resolve in a public hearing and a choice of who owns the fishing boats. Test clue readability from a normal walking camera and verify that players learn to move the fire away from the seal before the reflected bolt. Keep the timing, warning geometry, damage and resume state in agreement.

## 2026-12-23 — Compact skills and field performance

N keeps the world, player, target and both rows of spells in view. The book now separates the quick decision, the complete rules and the talent path. Check whether a new player can find an unbound attack and perform the suggested chain on a dummy. Preserve inspection without casting and use the player's actual key assignments.

The first six-view comparison favours specialized ground and scenery shaders. Keep the general path available for comparison. Track the reported sustained 5–10 FPS outside the village with the [field checks](START_AND_DEBUG.md#spellbook-and-travel-checks) and a foreground session. Check coordinates, build configuration and presentation waits alongside the matching GPU work. A hidden trip alone cannot close the issue.

Revisit Mirestead (−91.7, 90.3) first. A repeated run stalled for 3.25 seconds while preparing the scene. The Ashen Pass (43.2, 83.2) and the Sundered Bastion (8.5, 24.1) produced the longest travel frames in the first Release and Debug runs respectively. Separate thread CPU time, render stages and presentation waits using the scene breakdown before changing draw distance or content.

## 2026-12-23 — Reading abilities and travelling across the province

The [spellbook and travel checks](START_AND_DEBUG.md#spellbook-and-travel-checks) now cover unlock-ordered rows, missing bindings, the separate mechanics view and whole-path drafts. Preserve the direct path from a spell to its upgrades and the ability to move while editing the bars. The next usability check is a first-time player finding a missing ability, assigning it and planning a level-nine path without consulting a guide.

Keep the reported 5–10 FPS issue open until a long foreground play session identifies the location and dominant frame phase. Use the F3 hitch coordinates and session report alongside the four reproducible trips, including the northwest corner. Keep character detail, shadow quality and map contents unchanged while investigating.

## 2026-12-23 — Salt Cutters

[Salt Cutters](START_AND_DEBUG.md#salt-cutters) follows the fleet signal. Publication starts a pursuit after the fishing boats leave. The decoy lets the player prepare a boom and trap the first runner. The gunners use both batteries to stop the two-masted flagship. Their sweeping chain strips Korda's armour when the hero jumps clear.

Next, follow the sealed tide ledger back to the mainland. Let the pilot identify the buyers at the quay. The public warning gives the fishermen a chance to testify, while the ambush preserves evidence in the first hold. Keep both paths accessible from a completed lighthouse save.

## 2026-12-23 — Spellbook and travel

The active priority is readable character progression and responsive travel across the province. [The N window](START_AND_DEBUG.md#spellbook-and-travel-checks) separates active spells, passive upgrades and saved builds. The navigation index now covers the mainland and detached station. Keep the outer roads in regression checks alongside the village.

The book now keeps the live action bars visible. The short six-site moving-marker and combat pass is covered in [progress](progress.md). The active-session report includes area totals and coordinates for slow frames. Next, investigate long sessions at native desktop resolution, especially the reed beds and sustained sub-10 FPS reports. Compare those with cold entrance and device recovery. Coverage of the offshore station now includes gunnery and the boarding fight.

## 2026-12-23 — The Glass Light

[The Glass Light](START_AND_DEBUG.md#the-glass-light) takes the rescued gunners to a new offshore station. The trial seal opens the western store. Orsen's testimony points to one of three relief keepers. Installing the lens lets the player time three signals for a relief ship. In the courtyard the same lens counters Veyr's mirrors. Public charts and the private decoy produce different replies from the fleet.

The fleet reply leads to [Salt Cutters](#2026-12-23--salt-cutters).

## 2026-12-22 — Black Sail

[Black Sail](START_AND_DEBUG.md#black-sail) carries both Black Tollhouse verdicts to the customs anchorage. The inventory and password routes converge when both gunners are free. Their cannon shots break through Runa's protection. Lead the mortar, survive the second barrage and launch the skiff.

The gunners' passage continues in [The Glass Light](#2026-12-23--the-glass-light).

## 2026-12-22 — Black Tollhouse

[Black Tollhouse](START_AND_DEBUG.md#black-tollhouse) pays off the evidence chain. A warrant wins protection from the first tower shot. The other routes use the quay witness or the customs book, even after both doses are spent. Stop the cable carriage, fight Orsen under four firing towers and decide whether to prosecute him or recruit him.

The verdict now determines the boarding route in Black Sail.

## 2026-12-22 — Salt Mill

[Salt Mill](START_AND_DEBUG.md#salt-mill) follows the log or witness from the quay to a working sluice. Reverse pressure on the mill floor to open Radek's armour. The receipt names Provost Orsen. Keeping the evidence or saving two medicinal doses changes the outcome at the infirmary.

## 2026-12-22 — Drowned Quay

[Drowned Quay](START_AND_DEBUG.md#drowned-quay) takes Lea's chart to a wreck on the north shore. Cut the moorings on the ebb to isolate Veles or signal three mirrors to gain cover from the tower against both guards. Use the opening in each breaker to trigger the tuning fork. The saved route determines which evidence Lea receives.

## 2026-12-22 — False Call

[False Call](START_AND_DEBUG.md#false-call) follows the manifest back to the south gate and the field infirmary. The driver identifies Miron even after the loss of all three cases or the last dose of medicine. Lea's fork offers healing or retaliation. The player turns Miron's tracking beam against three bells, then turns a delayed ground strike against the bellkeeper himself.

## 2026-12-22 — Dawn Trail

[Dawn Trail](START_AND_DEBUG.md#dawn-trail) continues the night watch. Surviving lights open the mirror route. Wheel tracks lead to the same camp even after a lamp is lost. The approach changes the ambush. Three choices on the way home determine both the rescue payment and how many healing draughts the rescued driver can hand out at the south gate.

## 2026-12-22 — Last Vigil

[Last Vigil](START_AND_DEBUG.md#last-vigil) follows the first timber delivery. The player can issue the recovered crates as oil or repair kits, guard the two lamps through seven incoming shells, fight a patrol and its captain, and collect a performance-based payment. A hero with no crates can turn back every shot with the mirrors.

The missing wagon and the alternate trail are now playable in [Dawn Trail](#2026-12-22--dawn-trail).

## 2026-12-22 — After the bell

[Reconstruction and the first load](START_AND_DEBUG.md#after-the-bell) carry the siege score into a different job and a persistent change at the gate. The carpenter salvages the rams and the scout restores a signal route. Both open two-way travel to the sawmill. The optional timber run pays for what actually arrives.

The delivery now leads into [Last Vigil](#2026-12-22--last-vigil).

## 2026-12-21 — Dawnwatch under siege

[The village defence](START_AND_DEBUG.md#dawnwatch-under-siege) carries the investigation's outcome into a three-wave battle. The player can divert a marksman or a raider, fire the village winches and fight beside the gate. A failed wave can be retried. The watch pays for the surviving gate after the marshal falls.

The aftermath now leads into After the bell. The original defence receipt and older travel stops remain available.

## 2026-12-21 — The broken seal

[The scout's investigation](START_AND_DEBUG.md#the-broken-seal) follows the night return. Both leads work independently. Extra evidence changes the western trap layout or the eastern enemy roster. The surviving cargo and defeated captain leave visible changes after the report.

The seal and powder now carry forward into [Dawnwatch under siege](#2026-12-21--dawnwatch-under-siege).

## 2026-12-21 — Night crossing

The [night evacuation](START_AND_DEBUG.md#night-crossing) now follows delivery. Two independent lookouts can be avoided or engaged. The light setting changes visibility and the scout's pace. Returning leaves two survivors and the watch standard in Dawnwatch.

The rescued scout now offers The broken seal. The ordinary quest log and gate rehearsal remain independent.

## 2026-12-21 — Relief convoy

The [relief convoy](START_AND_DEBUG.md#relief-convoy) follows the northern signal. Both routes, two ambushes, physical interceptions, broken-axle recovery and permanent access to the field infirmary are playable. The first ambush remembers how the post fell.

The stocked shelter now unlocks Night crossing.

## 2026-12-21 — Northern orders

The [northern road](START_AND_DEBUG.md#northern-orders) now continues the gate contract. A courier carries the alarm history into a pursuit. Interception, listening and discovery lead to different encounters, rewards and signal colours. Securing the fire opens return travel between three stops.

The lit signal now unlocks the relief convoy.

## 2026-12-21 — The silent bell

The southern gate now has a [playable side contract](START_AND_DEBUG.md#the-silent-bell) available from level one. Two approaches can change the number of enemies, the order in which they fight and the reward. Returning to town, saving, dying and practising in the gate drill preserve the contract.

The recovered ledger now opens Northern orders. Both the silent win and the alarm carry over after saving and loading.

## 2026-12-21 — Crossfire at the gate

Mixed patrols now coordinate during a lance windup. A free Reaver moves to one side of the firing lane while a Wraith commits to its original heading. The [gate drill](docs/blender-assets.md#gate-drill-review) provides a repeatable encounter for any campaign character. It supports interruption, retreat behind masonry, an open sidestep and a Priest converting a heal to protection.

The silent bell above brings this encounter into the campaign. F6 remains available for practice.

## 2026-12-21 — A second exchange at Old Pine Lodge

Wolves and boars now follow a bite or charge with a different committed attack. The player can break sight behind the pines, wait out the search or leave the hunting ground, bind wounds and return. A [four-class capture](docs/blender-assets.md#old-pine-pursuit-review) follows the entire climb and descent with the same two enemies.

The mixed patrol follow-up is covered by the gate drill above.

## 2026-12-21 — Prayer under pressure

A wounded priest can finish Greater heal, convert it into a short ward, or abandon the cast to step out of a rush. The cast bar marks threats that could land before the heal. The [ten priest approaches](docs/blender-assets.md#moving-priest-review) cover Old Pine Lodge and Slate Quarry, including early expiry, partial protection and a counterattack committed to a different enemy from the current selection.

## 2026-12-20 — Scout draw, disengage and pursuit

The scout can pin an attacker, choose an exit before the arrow leaves the bow and fire at a second threat on landing. The ground marker and cast bar show whether a short step, a tree or the nine-metre limit will interfere. [Ten recorded approaches](docs/blender-assets.md#moving-scout-review) cover both flanks, early and late cover, a cancelled draw, a chest blocking the step and a five-shot sequence.

## 2026-12-20 — Moving spell release and escape

The mage can aim at a wolf, switch to a charging boar and blink away on release. The projectile keeps its original target. The player can cancel a preparation with X or break its line of sight by stepping behind cover. The [seven approaches](docs/blender-assets.md#moving-mage-review) show both outcomes from the player camera, including a paired escape at Old Pine Lodge.

## 2026-12-20 — Sword, shield and moving riposte

The warrior can interrupt a wolf, select the boar mid-swing, turn into the charge and answer while strafing. Ctrl+Tab cycles the visible attack rows. The HUD distinguishes a predicted contact from a confirmed interrupt, parry or return hit. The [moving counter review](docs/blender-assets.md#moving-counters) includes the same approach without a guard and a late failure by the chest.

## 2026-12-20 — Mixed encounters at the caches

Old Pine Lodge and Slate Quarry now have mixed wildlife. Wolves take a shoulder beside a charging boar. The warning follows the likely stop point, including a short run into cover. The [five-take review](docs/blender-assets.md#mixed-wildlife-review) compares two simultaneous threats, a lateral escape, two orders of shield contact and a collision at the pine chest.

## 2026-12-20 — Frontier wildlife on slopes

Four [wildlife performances](docs/blender-assets.md#frontier-wildlife-motion-2026-12-20) now connect the last stride to a low bite, rising lunge, short tusk hook or full toss. The wolf commits its jump before contact. The boar keeps its running feet through the rush. A miss, absorption and counter-hit have separate timing. The eight-take hunt review compares both directions on a hillside.

## 2026-12-20 — Frontier patrols and boss attacks

The eight biped roles now use the separate Frontier performances. Their last pursuit step, planted wind-up, impact and recovery follow movement and the committed attack. The spear and the heavy axe keep both hands on the haft. A warrior can intercept a close or extended strike without pulling a second attacker into the block. The review tool records eight live attacks on the hillside. See [Frontier motion](docs/blender-assets.md#frontier-patrols-and-boss-motion-2026-12-20).

## 2026-12-18 — Shield contact and the fifth motion atlas

The warrior can rehearse a guard and return in the creator. In a fight the defender raises the shield during the short guard window. The attacker's recoil needs a real absorption. Only a connected return can drive the second reaction. The native axe and spear use rigid grips and their own blade paths. See [the motion notes](docs/blender-assets.md) for the capture and verification tools.

Warrior, scout, mage and priest movement now uses the V foot markers and authored eye performance. Live tracking and deliberate expression inspection retain priority.

## 2026-12-18 — Attacks while moving on slopes

Motion Atlas IV introduced the four playable styles in the field and the editor. The feet and pelvis keep their gait under the attack. The weapon follows the committed target across elevation changes and the cloak follows the shoulders during reversals. The [field review](docs/blender-assets.md) pairs each mobile attack with a stationary control.

## 2026-12-18 — Practice the attack sequence

The creator and training yard now share the same three skills for the warrior, scout, mage and priest. Inspect a release in the editor, then target a practice dummy and repeat the sequence using the current action bar. The timing aid reads primary contacts from combat and only awards a completed repetition when the heavy attack consumes the chain. Existing alternate routes retain their usual chain display.

The field review above covers strafing, retreat and stationary attacks on a slope, including shield and cuff vertex checks.

## 2026-12-18 — Hero performances

The warrior, scout, mage and priest now share the [hero motion import](docs/blender-assets.md) between gameplay, equipment inspection and character creation. The stage offers quick and heavy attacks, defense, hit response, key-pose seeking and quarter speed. The field controller combines those movements with existing contact, cast and movement timing.

The follow-up review covers shield and sleeve clearance during interrupted recovery. See the attack sequence and practice notes above.

## 2026-12-18 — Characters in motion

The creation and restyling stage now plays full-body runs, direction changes, jumps with recovery, equipped attacks and facial expressions. The timeline lets the player hold a pose, rotate, change lighting and inspect headgear. The [character art notes](docs/blender-assets.md) cover the shared motion path, new pigment controls and compatibility through save version 29.

The player wardrobe now follows the final leg and arm poses. Mage and priest hems lift around the knees, shoulder pieces hinge during an attack and the lining meets the neck under the jaw. The [wardrobe review](docs/blender-assets.md) captures eight identical poses in the editor and outdoors for comparison.

Boots now roll from heel to toe and bend through the forefoot. Foot placement follows both slopes of the ground, and the player takes shorter steps uphill and downhill. Step sounds now follow the loaded foot and sample its ground material. The [footwork review](docs/blender-assets.md) includes close views of the climb, descent, traverse and landing. The skirt lining reduces the embroidery on steeply stretched faces.

The western warehouse now has a walkable raised deck. Its four approaches share support, traction and contact sounds. The landing review exercises a running jump from soil to boards. The [Dawnwatch notes](docs/blender-assets.md) describe the village surface maps and the capture command.

Next, inspect the backs of the knees and the inner hem on sharp reversals and at the edge of a ridge. Check the transition from a cross-slope to stairs with each body size and a long robe. At portrait distance check the hairline and hood against a bright sky. Keep the editable models and NPC identities intact.

## 2026-12-18 — Portraits II

The native player editor now includes ten authored looks, two-parent facial blending, 41 shape channels, independent facial hair, iris and complexion details. These settings follow the hero into the wardrobe and world. The [export and save notes](docs/blender-assets.md) explain the new asset and version 28 compatibility.

## 2026-12-17 — Equipment, motion and inspection

The character window supports multi-slot fitting, turn and zoom controls, per-hero equipment visibility and attack previews. Both player bodies have been reviewed in four classes. Long hair now follows movement, including its cast shadow. The [wardrobe report](docs/wardrobe-motion-2026-12-17.md) records controls, remaining limits and short and extended DirectX measurements.

Next, sample crossed-arm, dodge and landing extremes for clipping between the hood, gloves, collar and weapon. Validate the new portrait source set against the existing head coordinates, shared base keys and texture budget before building a versioned runtime export. Keep the current player saves and all NPCs intact. Record a longer interactive play session with GPU clocks and frame pacing before making performance claims.

## 2026-12-17 — Saved heroes and inspection lighting

Players can change an existing character's appearance without restarting the campaign. Direct tabs, drag controls, undo and redo, press-and-hold comparison and three animated lights support inspection of the supplied face and hair assets. The stage uses a close camera and local self-shadows. See [character stage](docs/character-stage-2026-12-17.md) for controls, save guarantees and render checks.

The follow-up inspection of hair, hood fit and equipment camera cost is recorded above.

Authored character creator (2026-12-04): integrated the supplied four hairstyles per sex, twelve identity keys, young/old age keys, independent cheek/brow scars, three iris patterns and four scar materials. Four appearance pages retain undo, randomization, class/sex navigation and saved world/portrait identity. Version 26 migrates older saves. GPU morphs precede facial animation and share color/shadow poses; original Blender files, all 37 maps and NPC identities are preserved. See `docs/blender-assets.md` and the character-creator acceptance checklist. Next: subjective hairstyle/material review in varied world lighting and further authoring-driven polish, while retaining the existing engine roadmap and measured-performance requirements.

Pre-input GPU admission (2026-12-03): the interactive loop now obtains GPU queue capacity and handles viewport resize before input sampling. Pending capacity waits wake for native messages and always return to lifecycle checks before a simulation step. The existing two-slot queue, presentation ceilings, VSync and gameplay timing remain intact. Session reports measure pre-input waits, CPU input-to-preparation/Present age and deadline lateness separately for world and selection. Native controlled-delay, short-tap, focus/modal/close and exact-image checks pass; see `docs/frame-admission-2026-12-03.md`. Next: collect actual long-session phase/age reports and target the measured bottleneck before selecting interpolation or bounded worker scheduling. This remains synchronous; no ordinary FPS or display-latency claim.

World UI feedback ownership (2026-12-03): the const HUD painter now returns only owned hit geometry and narrow display reconciliation, not an entire input controller. Game rejects stale, duplicate, reordered, foreign-session and wrong-viewport results. Resize clears old hit targets; hidden HUDs clear invisible controls; pending windows block click-through; current-frame geometry drives hotbar removal hints. Warmed capture/installation reuse storage. See `docs/world-ui-feedback-2026-12-03.md`. World and selection feedback boundaries are now explicit. Next: measure presentation age/pacing, then design previous/current interpolation and bounded scheduling with lifecycle cancellation. Execution remains synchronous; no render-thread or FPS improvement is claimed.

Selection/creation presentation ownership (2026-12-03): the roster, calling browser and identity editor now consume an owned SelectionFrame with evaluated metadata, prepared body pose, bounded effects, outgoing class transition and captured language. Production reuses packet/output storage. Name-layout feedback validates source identity, state revision, publication, viewport and draft; resize discards stale glyph metrics. Retained packets survive source destruction and graphics device replacement. See `docs/selection-frame-ownership-2026-12-03.md`. Next: measure presentation interpolation/pacing, and validate session/viewport ownership of in-world hit-region output before bounded scheduling. Execution remains synchronous; do not start workers against mutable Game, UI caches or DX11 state.

World render ownership (2026-12-03): gameplay rendering now consumes an independently retained RenderFrame containing the camera, evaluated actor presentation, bounded effects, NPC/wildlife state, HUD/UI state and language. Production Game uses the same publication path as native retention tests. The large scenery cache stays consumer-side; warmed publication reuses storage. Retained frames survive session replacement/destruction and DX11 device replacement. See `docs/render-frame-ownership-2026-12-03.md`. Next: publish the separate character-selection/creation preview, then measure interpolation and bounded scheduling with explicit session/viewport cancellation. Rendering remains synchronous; do not start a worker against live Game or mutable renderer state. Existing visual quality, combat timing and class rules remain unchanged by this engine pass.

Performance acceptance (2026-11-30): camera-independent static far shadows, metadata-only runtime scenery bounds and opt-in actual-session phase reports are implemented. Measured gains and the 18,000-frame retention run are recorded in `docs/performance-review-2026-11-30.md`. Next: capture the user's reported long-play stalls with --profile-session, measure cold scene/cache construction, and validate minimum-spec hardware. Warmed local benchmarks are not a claim of universal stutter-free play. The hardware-only DXGI handle retention remains open; exact engine GPU lifetime probes pass. Male/Female creation and save-version-25 migration are connected; remaining character work is subjective equipment/foot placement acceptance with the existing retargeted clips, not a new female animation library.

Memory/quality checkpoint (2026-11-26): compact in-place far-shadow validation removes redundant key storage/copies; native audio/font reinitialization now preserves ownership. Renderer/window/audio lifecycle tests and a four-class accelerated soak cover memory, real combat/casts, panels, resolution changes and exact GPU resource destruction. Both public builds and 30 baseline captures are verified without changing visual settings or gameplay timing. See `docs/memory-lifetime-2026-11-26.md` for measurements, Debug CRT evidence and the separately reproduced hardware DXGI handle-retention limitation. Future profiling should extend to multi-hour interactive sessions and presentation latency; do not lower art quality or modify the user's driver/system settings to conceal resource costs. Complete presentation ownership remains the next engine architecture milestone.

GPU work budget (2026-11-26): gameplay presentation is capped at 60 Hz and character selection/creation at 30 Hz through message-aware native waits; VSync and wall-time simulation admission remain intact. Inactive message traffic cancels session state once rather than rebuilding snapshots repeatedly. The renderer caches exact immutable far-shadow depth, refreshes on caster/LOD changes, and draws dynamic shadows every frame. Native comparison preserves all four Full-HD workload images and 26 public smoke captures. GPU median cost falls in the paired Release workloads, with additional 4 MiB depth storage and nonuniform CPU costs recorded explicitly in `docs/gpu-work-budget-2026-11-26.md`. Continue complete presentation ownership next; cache partitioning and LOD invalidation are a future separately profiled task, not a reason to change source models or lower visible quality.

HUD publication (2026-11-26): in-world HUD and all gameplay panels now consume owned evaluated values, inventory, quest/ability state, actor warnings and accepted step events. Build previews and transaction availability share read-only rules with authority. Health trails, walking guidance and hover dwell advance during game updates, including with a hidden HUD; drawing cannot tick those clocks. Native full-frame retention checks cover four-class casts, panels and a real dialogue. See `docs/hud-publication-2026-11-26.md`. Next: complete presentation ownership across camera, solved animations/effects and UI layout before measured interpolation or concurrent rendering. Models, map content, class expansion and visual polish remain deferred.

Audio device boundary (2026-11-25): Game now publishes owned listener/music/preparation state, accepted cues, living emitters and a copied selection audition. Native playback consumes this packet without traversing live Simulation. Monotonic packet sequences reject duplicate/stale delivery; per-cast tokens separate cancelled and replacement preparation tails; accepted source keys prevent delayed warnings and orphaned tails from attaching to replacement actors. Threat music includes pursuing wildlife and the active trainer. See `docs/audio-publication-2026-11-25.md`. HUD read views are completed in the checkpoint above. Next: complete presentation packets, then measured interpolation and separately profiled preparation work. Execution remains synchronous; sound content, class kits and visual polish remain deferred.

Engine-first direction (2026-11-25): prioritize execution/resource ownership, shader contracts, frame scheduling and engine diagnostics. Map/landscape content, VFX design, class expansion and interface polish are deferred by the current instruction. The first foundation pass implements bounded DX11 device reconstruction without replacing the game session, explicit frame/resize/portrait lifetimes and build-time C++/HLSL constant-buffer validation. See `docs/engine-lifecycle-2026-11-25.md`. The second pass adds shared vertex/resource/skin-palette contracts and native VS/PS/OM binding ownership: explicit subresource hazard handling, device checks, transactional rejection, repeated-call suppression and lifecycle cleanup across all existing passes. See `docs/render-bindings-2026-11-25.md`. The execution pass now adds an accounted variable-step frame clock, bounded native message processing, pause/resume resynchronization and fixed-size keyboard edge capture with press-time modifiers; see `docs/engine-execution-2026-11-25.md`. The texture-preparation pass now runs all nineteen embedded surface/UI/effect image decodes on one bounded CPU worker, with consumer-held memory reservations, cooperative cancellation and owner-thread GPU upload; native loading pumps close/quit messages and joins/drains preparation before a renderer can be replaced. See `docs/texture-preparation-2026-11-25.md`. The command-boundary pass separates admitted simulation steps from presentation updates using owned event receipts, raises the fixed combat-event capacity to 64 with overflow counters, and adds bounded one-shot sound delivery plus opt-in same-build command replay. Both phases have CPU diagnostics; see `docs/command-boundary-2026-11-25.md`. The actor-snapshot pass now publishes owned player/outfit, hostile/trainer/dummy/target and danger-warning state for animation, actor drawing and cast attachments, with lifecycle refreshes and identity-preserving binding; see `docs/scene-snapshots-2026-11-25.md`. The frame-scheduling pass now divides admitted display frames into at most six simulation steps of at most 1/120 s, preserves held controls while executing edge actions once, and returns owned step/frame event receipts with authoritative intra-frame offsets. Trade/UI requests survive early substeps and reset boundaries cancel outgoing controls; see `docs/frame-scheduling-2026-11-25.md`. The earlier CombatReleaseTests lighting failure was a roof-occluded camera fixture; an unobstructed view now passes the unchanged light/material assertions. The world-publication pass now captures projectile target/contact data, player combat status, class preparation/opportunities, spell lighting, court/supply/ritual/anchor views and floating combat text. Dynamic 3D consumers use the published frame; court attachment resolves captain identity rather than roster order. See `docs/world-publication-2026-11-25.md`. The audio device and owned HUD boundaries are completed in the checkpoints above. Next: complete presentation packets, then measured previous/current interpolation if introducing an accumulated fixed clock; then separately profiled mesh/audio/world preparation. Current stepping is synchronous and consumes admitted frame time without accumulated debt. The current texture path is not general gameplay streaming. Earlier content acceptance tasks remain recorded below for a later phase.

Simultaneous quest HUD (2026-11-21): the campaign and six accepted provincial commissions now share a live tracker with direct route switching, actual progress and gold delivery markers. A bounded, animated activity feed reports real acceptance/progress/readiness/delivery, including untracked objectives, without replaying loaded work. Finished campaigns and veteran rehearsals retain distinct states. See `docs/quest-tracking-2026-11-21.md`. Next: combined live quest traversal, patrol/combat readability and reward acceptance, then richer world objectives. Models, icons and class-kit expansion remain deferred.

Post-fight spoils (2026-11-21): E and an explicit HUD collect button now recover all eligible remains within the original reach/visibility rules. The card previews real contents and reports accepted rewards, including partial/full-bag outcomes. Corpse bundles remain atomic and finite wildlife rewards persist; blocked bundles stay available for retry. See `docs/area-loot-2026-11-21.md`. Next: live group-fight and active-patrol traversal acceptance, then richer world objectives; models/icons/class-kit expansion remain deferred.

Province walking guidance (2026-11-21): the atlas/minimap now show a clearance-tested dotted route to the live objective or an overriding player pin. The tracker has a camera-relative next-leg arrow, terrain-aware walking distance and arrival/unreachable states. Solid caches use an accessible near-face approach rather than routing into their collision. Guidance remains read-only, reuses valid paths and resets with the character. See `docs/walking-guidance-2026-11-21.md` for verification and limits. Next: active-patrol traversal/readability acceptance and richer world objectives; model/icon/class-kit expansion remains deferred.

World interaction feedback (2026-11-19): supply recovery, court seals, anchor stabilization and beacon holding now share a framed action-dock meter with authoritative completion/interruption receipts. Southern recovered goods leave the live world and stay absent after load/turn-in; active cache recovery has terrain-following progress. Existing models and quest rules are preserved. See `docs/world-interaction-feedback-2026-11-19.md`. Next: full on-foot caravan approach/delivery and combined interaction/combat readability acceptance, then richer world objectives.

Enemy perception checkpoint (2026-11-19): ordinary pursuers now investigate a last observed position after losing line of sight, search briefly and return home after five seconds without reacquisition. Hidden player movement cannot redirect the search or melee flank; active control effects are not shortened by its deadline. Loaded hidden encounters begin local searches without invented knowledge. Boss/training rules and save format remain unchanged. See `docs/enemy-perception-review-2026-11-19.md`. Next: live doorway/terrain/multi-enemy acceptance alongside caravan approach and delivery, then richer world objectives.

Southern caravan patrols (2026-11-18): six supply guards now follow collision-checked out-and-back routes with turning, acceleration, endpoint observation and return-to-post lifecycle. Routes consider all stores, yielding tested 13–15 second collection windows instead of shifting obstruction to a neighbouring cache. Actual three-second nonlethal collection succeeds with live patrol phases at 30/144 Hz. Bilingual quest instructions explain the opportunity. See `docs/supply-patrol-review-2026-11-18.md`. Next: full on-foot approach/delivery acceptance and richer world objectives; models, icons and class-kit expansion remain deferred.

Melee group formation (2026-11-18): ordinary humanoid pursuers use recovery windows to open a crowded front and approach from distinct angles. Bounded local choices respect occupied corridors, player clearance, terrain/scenery, sight and home leash; roots, stuns and committed warnings remain planted. Existing wildlife/ranged/boss tactics and class kits are preserved. See `docs/enemy-formation-review-2026-11-18.md`. Next: live camp/doorway/slope acceptance alongside the southern supply route; richer world objectives remain next, with models/icons/class progression reserved for the user's design documents.

Southern supply recovery (2026-11-18): the three caravan caches now require an uninterrupted three-second recovery with a labelled quest-tracker meter. Movement, jumps, attacks, damage, lost reach/visibility and control cancellation abort the operation. Loading never resumes a pending recovery; completed caches and the original return-to-Tessa reward remain persistent and single-use. Nonlethal recovery remains possible through patrol avoidance, distraction or control. Next: live difficulty/readability acceptance of the caravan route, then richer world objectives; icons, models and class progression remain reserved for the user's separate design documents.

Cooperative hostile groups (2026-11-18): nearby humanoid enemies can join an ally's pursuit after a 0.65-second awareness period; wolves and boars assist only their own species. Receivers turn toward the player during awareness. Both caller-to-receiver and receiver-to-player visibility, a 5.5 m help radius and the receiver's home leash constrain recruitment. Bosses, trainers, dummies, returning actors, protected court actors and encounter replays do not gain this behavior. Next: playtest camp pulls and pack fights for readability and difficulty before expanding encounter objectives. Icons, models and class progression remain deferred to the user's forthcoming dedicated design instructions.

Audio scheduling checkpoint (2026-11-18): empty effect voices no longer submit spatial filters, matrices or volumes every frame; newly accepted sounds resume full processing immediately. The shared reflection bus remains alive for existing tails. Continue profiling active encounter audio and roster transitions; whole-game CPU/FPS gains from this change are not yet quantified.

Render efficiency checkpoint (2026-11-18): compact skin-weight storage, native-size surface arrays, used-prefix palette uploads and a two-submission native GPU event queue reduce render memory and CPU waiting without changing models or scene density. Matched Full HD hidden workloads show roughly 65–72% less process CPU per frame and 32% less resident memory; GPU/frame times remain broadly similar. See `docs/performance-review-2026-11-18.md` for exact measurements, unchanged captures and the reproduced pre-existing face-shadow/geometry-budget failures. Next: sustained visible gameplay with audio, repeated roster/world transitions and focus/display changes; a hidden benchmark is not long-session leak or VSync-limited performance acceptance. Class-kit expansion stays deferred.

Environmental-audio checkpoint (2026-11-18): shared combat sound now has height-aware placement, partial solid-wall/terrain occlusion, smoothed native filtering and a short architectural reflection bus. Moving enemy emitters retain actor identity; accepted contacts retain their world position. Lifecycle boundaries clear wet tails safely, with an actual native-DSP before/after review and focused regressions described in `docs/world-acoustics-2026-11-18.md`. Next: interactive four-class listening acceptance in the field, beside architecture and across ridges, together with the existing moving-combat VFX/camera checks. Portal/material acoustics and HRTF remain future work; continue shared-engine polish while class-kit expansion stays deferred to the user's explicit design plan.

Camera polish checkpoint (2026-11-18): the user's current camera rule supersedes automatic prop avoidance. Trees, roofs, walls and awnings may occlude the actor without changing the selected boom distance; terrain protection remains. LMB supplies independent free look, RMB retains body steering, accepted dual-button gestures share native cursor capture, and stationary world targeting commits on release instead of changing targets during orbit. UI-origin motion cannot leak into a fresh camera gesture. See `docs/camera-controls-2026-11-18.md`; physical mouse/focus acceptance remains in the first manual checklist. Continue shared engine/combat polish without expanding class kits.

Combat pressure checkpoint (2026-11-18): the native renderer now supports bounded, depth-clipped world-space refraction and continuous rolling terrain fronts for confirmed four-class hits. Scene copying/scissoring, opaque-silhouette rejection and world-only composition protect the interface and enemy warnings. A cross-refresh particle-tail tick-boundary defect is also corrected. See `docs/combat-pressure-review-2026-11-18.md` for implementation and acceptance evidence. Next: interactive near/normal-camera review of strong impacts on slopes and beside scenery, then remaining shared environmental/audio response. Keep class-kit expansion deferred to the user's explicit class-design plan; full reference fidelity is unfinished.

Shared impact foundation (2026-11-18): four-class confirmed contacts now drive a bounded 120 Hz physical aftermath with terrain/scenery sweeps, surface response, settling and element-specific debris. Detached ice/embers and steel/arrow debris have moved out of stateless render formulas; incoming direction and event frame tails remain authoritative. The 96-particle pool shares existing effect budgets and never displaces hostile warnings. See `docs/physical-impact-review-2026-11-18.md`. Current direction: prioritize shared engine and combat infrastructure; defer further class-kit/balance expansion until the user's explicit class-design plan. Next: full-speed encounter acceptance on slopes/near buildings, then shared environmental response for remaining non-particle effect layers and spatial audio. Full reference fidelity remains open.

Action-bar readability checkpoint (2026-11-18): the current request supersedes the November 11 compact action-bar default. Full HD slots are now 81 pixels wide instead of about 55, with an independent 80-120% menu setting, immediate conflict-safe persistence, legible key plates and measured full-description tooltips. The cast stack, drag artwork, picking and nameplate reservations follow the dock; releasing between cells no longer removes a spell. Original icon artwork, combat rules and models are preserved. See `docs/action-bar-readability-2026-11-18.md`. Next: full-speed four-class encounter acceptance with the larger HUD, then individual action silhouettes and balance of the expanded Priest kit; full reference parity remains open.

Four-class finisher / Priest discipline checkpoint (2026-11-15): Priest now has fourteen active abilities, including target-centred Consecration/Ascension, a real interrupt, exposure-consuming Judgment and an alternating basic/link/verdict chain. Seven original icons and full Russian descriptions reach the existing book and character previews without rebinding saved hotbars. Warrior returning cuts, Scout bow follow-through, opposed Mage fire/frost and Priest descending lances distinguish the four finishers. Base damage inspection shares the committed multipliers. See `docs/four-class-actions-review-2026-11-15.md` for sampled reference evidence, native movies and validation. Next: balance the new Priest kit against actual multi-enemy pulls and compare full-speed action silhouettes at near/normal cameras, retaining clear hostile warnings. These concrete additions do not complete 1:1 reference fidelity; models and authored clips remain unchanged.

Crowded encounter readability (2026-11-15): terrain-aligned danger materials now show the actual cone/quake-ring union, fixed damage boundaries, safe gaps and moving preparation waves. Quake, Tempest and Execution/Veil lance have distinct hand-bound preparations. World warnings and the incoming board share danger-first selection, preventing earlier safe casts from hiding a real threat. Seven focused native suites pass in both Debug and Release, including slope/occlusion, lifecycle and HUD picking checks. See `docs/encounter-readability-review-2026-11-15.md` for four-class normal/far captures, measured budgets and validation. Next: individual player-action silhouettes and full-speed human encounter acceptance, then remaining audio/reference correspondence. Models, faces and combat rules are preserved; networking remains deferred and complete reference parity remains open.

Four-class opportunity presentation (2026-11-14): Riposte follows the real blade, Pursuit follows the bow socket, Confluence holds distinct fire/frost/arcane forms and gathers them into a moving cast, and Benediction distinguishes held blessing from its offensive expenditure. A compact framed HUD strip shows actual timers, target-bound elemental progress and current eligible bindings without covering status icons or cast meters. Seven selected suites are covered in both Debug and Release; ordinary Ninja game/launcher builds and startup captures pass. See `docs/class-opportunities-review-2026-11-14.md` for the accepted four-class native movie and measured limits. Next: full crowded encounter acceptance, individual action silhouettes and remaining reference correspondence. Complete 1:1 parity remains open; this pass changes presentation of existing mechanics, not their damage or timing.

Class preparation and release continuity (2026-11-14): Warrior preparation now uses real blade endpoints; Scout strong shots gather open air paths at the bow; Mage frost/arcane gather spatial crystals and intersecting spirals; Priest invocation and healing have distinct ascending streams. Frost, arcane and holy release retain and compress their gathered core. Accepted attack queues no longer lose the next action on a cooldown/deadline boundary. Reproduced legacy direction-only and PCL6 full-frame sword-grip reversals now use continuous outboard transitions without changing contact time or source grip endpoints. See `docs/class-casting-review-2026-11-14.md` for native evidence and validation. Next: sustained moving four-class rotations and warning readability with the current authored animation assets, then remaining encounter and class-action silhouettes. Full reference parity remains open.

Four-class impact checkpoint (2026-11-14): Warrior strong attacks now use different wide cutting planes; Scout strong shots have continuous physical air wakes and directional penetration receipts; Mage heavy fireball/meteor contacts compress and break into irregular sheets and billows; Priest holy flights/Sanctuary use flowing vanes and separated feather bands. A continuous filament shader supports these forms without new assets or persistent effect allocations. Native before/after actions keep identical accepted release/contact frames and existing cosmetic limits. See `docs/class-impact-review-2026-11-13.md`. Next: match individual animation/weapon action silhouettes and full-speed encounter readability against the recordings; complete reference parity and authored animation quality remain open. Models/faces and combat rules are unchanged.

Moving-target continuity checkpoint (2026-11-13): the moving four-class review exposed projectiles ending at stale release positions while damage landed on pursuing actors. Mage, Scout and Priest flights now follow the committed target through a bounded immutable path history; their wakes, light and contact direction share that path. Target selection cannot redirect the flight, and loss/death/load cannot fabricate contacts. The existing 16 KiB CPU and 6,144-vertex effect limits remain. See `docs/moving-combat-review-2026-11-13.md`. Next: live acceptance of crowd readability at near/far camera distances, ability-by-ability visual correspondence and richer authored action staging. This is a concrete combat-presentation repair, not complete reference parity.

Fire flow checkpoint (2026-11-13): preparation, release, flight and confirmed contact now share continuous advected flame sheets and a warped hot-core medium. The fire body stretches along the accepted path, compresses into its first impact plume and sheds stable born-on-path particles. Joined preparation streams also improve Priest casts. Existing effect/warning budgets and combat timing remain; native comparison and validation are documented in `docs/spell-flight-review-2026-11-13.md`. Next: moving-target/crowded four-class acceptance and directly matched recorded abilities. Full reference parity remains open.

Sustained spell presence (2026-11-13): revisited the second raid recording and replaced thin ground seals with four animated analytic materials on terrain-following patches. The real Mage frost field gains growing spatial crystals, drifting low mist and traveling frost veins; fire, holy and arcane aftermath gain distinct cooling/ascending/chasing patterns. Existing spell radii, timers and cosmetic budgets remain. Two 28-second native movies have matching accepted release/contact times; eight suites pass in Debug/Release and four built game hosts pass smoke checks. See `docs/spell-fields-review-2026-11-13.md` for concurrent-animation integration qualifications and evidence. Next: moving four-class/crowded encounter acceptance, ranged release/flight silhouettes and environmental reaction. Full reference parity remains open.

Combat-radiance checkpoint (2026-11-11): effects now have a bounded, depth-aware floating-point emission/glare pass before HUD composition, also clipped to creation viewports. Major Mage fire/frost/thermal contacts gain moving pressure fronts, local plumes and spatial crystals; Priest Sanctuary descends through light volumes and Absolution uses continuous returning ribbons. See `docs/spell-radiance-review-2026-11-11.md` for sampled reference evidence, native movies, validation and remaining limits. Next: sustained-area staging and moving four-class/crowded combat acceptance. Models and combat rules remain unchanged; full reference parity is still open.

Spell-volume checkpoint (2026-11-11): Mage/Priest flights now use oriented, animated participating media, continuous tapered wakes and fixed-time detached particles. Fire preparation/contact share the same material; ice has closed spatial facets and holy flight has swept open vanes. A native 720p60 before/after movie records six real spells with matching release/contact frames. See `docs/spell-volume-motion-2026-11-11.md`. Next: moving-target and crowded-encounter acceptance, richer sustained-area choreography and the remaining actor/action differences in the supplied footage. This replaces the old flat projectile body; it does not establish complete reference parity or alter models/combat rules.

Location composition checkpoint (2026-11-11): six village banks, 160 additional trees, authored roadside yards/stone shelves and bounded clustered undergrowth now replace much of the flat sparse settlement presentation. Ground weights include forest litter and architectural shelter; lower daylight, clearer distance layers and nearby practical lanterns develop the location atmosphere. Shared tree envelopes, proportion-preserving instancing and earlier foliage LOD selection keep the existing authored models unchanged. Save v24 relocates older actors covered by new scenery, including wilderness actors. See `docs/location-review-2026-11-11.md`. Next: refine outer slopes and regional ground/architecture composition against the supplied location recordings, then review live combat/camera readability on those routes. Complete reference parity remains open.

Attack-continuity checkpoint (2026-11-11): tracked blade trails now follow fixed-time grip/tip measurements instead of a detached generic crescent; ordinary/returning cuts therefore keep their own actual paths. Shared runtime channels carry stance and chest/pelvis loading across attack interruption in gameplay and creation. Palm crossover, cancellation and recovery fixes retain relaxed carrying alignment. The four-class single/cancelled and alternating-cut motion audit now meets its unchanged wrist-speed bound; authored gait/grip/flight checks pass after a carry correction. See `docs/learning-material-reference-pass.md` for native validation. Next: full-speed four-class combat and creation review, crowded warning readability and remaining staging/action-silhouette gaps. This does not complete reference parity or change models, combat balance or save data.

Directional contact checkpoint (2026-11-11): the PvE follow-up replaces shared Mage impact spokes with curled fire crests, depth-scattered frost shards and unfolding arcane planes. Priest hits descend through crossed shafts and open into vaulted ribs; Warrior cuts travel and Scout impacts eject directional chips. Secondary area victims retain smaller local receipts, and invalid/unconfirmed contact events cannot emit geometry. See `docs/learning-material-reference-pass.md`. Next: full-speed four-class rotations and crowded-warning acceptance against the recordings, then remaining creation/encounter staging and action silhouettes. These presentation changes preserve models and combat rules; complete reference parity remains open.

Earlier motion regression: the directional-contact checkpoint reported Warrior Sweeping steel at 20.8009 m/s against the unchanged 13 m/s limit. That checkpoint is superseded by the attack-continuity validation above, integrating the preserved concurrent motion work and repairing cancellation/alternating-cut discontinuities. Ground aftermath remains checked separately from short contact expiration. Passing these regressions does not establish subjective animation/reference acceptance.

Compact combat HUD checkpoint (2026-11-11): action rows, their hover cards/carried icons, cast/chain indicators, incoming-attack board and minimap now use a shared bounded desktop transform with matching picking/reservations. Native Full HD action width drops from about 888 to 604 pixels while small-window sizing remains intact. Vitality bars have faceted green/brass framing, cooldowns distinguish their final second from actual readiness, and cast-result frames/icons/text fade together. Next: full-speed acceptance of readability and spell interactions against raid/PvE playback, then remaining scene/staging and class-action silhouette differences. This UI pass leaves models and combat rules unchanged and does not complete reference parity.

Independent-hero roster and identity editing checkpoint (2026-11-11): the character menu lists actual heroes with names, class/level and eight-entry pages. Creation supports 32 independent profiles, including multiple heroes of one class, while preserving legacy files and returning from gameplay to the exact selected hero. Appearance dice and 32-step undo operate on existing colors with no model changes. Scout VFX now distinguish confirmed evasion from absorption. Next: full-speed acceptance of the four-class creation and crowded combat against the recordings, then remaining scene composition and action-silhouette differences. The new roster removes a functional limitation; it is not evidence of complete visual/reference parity.

Class presentation and defensive-contact checkpoint (2026-11-11): creation/roster class bands now carry beveled crests. The creation milestone page has a connected dependency graph, class artwork, delayed inspection and pinned complete descriptions with keyboard support; world N-key cards also show class-specific passive artwork and accurate recovery/barrier bonuses. Warrior, Mage, Scout and Priest now have distinct incoming-direction defensive contacts. Next: full-speed acceptance of creation and crowded combat against the supplied recordings, then the larger remaining scene/staging and action-silhouette differences. These improvements do not complete 1:1 reference parity; models and authored exports remain outside this UI/VFX pass.

Identity composition and complete rehearsal checkpoint (2026-11-10): the later creation footage informed a compact name plaque, shorter appearance bands, enamel/brass controls and an open identity-stage layout. Held rotation supplements single taps. Offensive demonstrations now include correctly timed strokes, projectiles, contacts and impact audio using live class/ability clocks; cancellation drains pending presentation safely. Active demonstrations suppress their own obstructing inspection card. Next: full-speed acceptance of the four-class creation flow and crowded combat, then the remaining visible differences in actor staging, authored action performance and encounter presentation. Models and authored source data are outside this UI/presentation pass; complete reference fidelity remains open.

Ability inspection and cast-result checkpoint (2026-11-10): creation Arts now has delayed cards with actual descriptions, progression gates and action/cooldown/range timings. Selected enemy casts distinguish accepted release, confirmed interruption and neutral stopping; target status slots remain stable with final-three-second expiry borders. Successful interrupts gain bounded class-colored fracture effects, and native review corrected overlapping cast/status captions. See `docs/learning-material-reference-pass.md`. Next: full-speed acceptance of creation and crowded combat, then the next visible reference gap in authored action silhouettes and encounter composition. Complete reference fidelity, final art and raid-scale gameplay remain open.

Ability choreography and rehearsal checkpoint (2026-11-10): Mage fire/frost/meteor/arcane/thermal and Priest invocation paths now share ability-specific body/free-hand channels between gameplay and creation. Open spell gestures release the staff support grip; vector-based wrist opening replaces wrapped angle interpolation. Priest preparations gain distinct paired streams, vaulted ribs and a directed ray, while arcane preparation adds orbiting facets. Creation Arts adds Replay, Stop and a preparation/release/recovery timeline with smooth interruption. See `docs/learning-material-reference-pass.md`. Next: compare these actions at full speed and normal combat distance, then refine authored action silhouettes and movement-to-cast transitions without changing accepted release timing. Final character/environment art, crowded encounter acceptance and complete reference fidelity remain open.

Class inspection and impact-afterglow checkpoint (2026-11-10): additional full-size creation/PvE samples informed delayed class cards with actual resource/ability descriptions, a 320 ms outgoing/incoming stage transition, and separate terrain-following Mage/Priest aftermath. Rapid inspection and manual controls override the transition; same-element ground traces merge and render after current combat cues within fixed history/geometry budgets. See `docs/learning-material-reference-pass.md`. Next: accept these changes in full-speed creation and crowded combat at normal camera distance, then improve class-specific action silhouettes and contact/recovery continuity against the latest PvE/raid clips. Final authored choreography, environment art and full reference fidelity remain open; this pass does not edit models or faces.

Creation identity and action-bar checkpoint (2026-11-10): Unicode cursor/selection/paste editing replaces append-only name input; literal nicknames remain distinct from translated UI captions. The appearance rail now has numbered teal/brass selector rows and the five existing swatches. Accepted activations and actual cooldown completion have separate, per-ability hotbar feedback that follows rearranged bindings. See `docs/learning-material-reference-pass.md`. Next: review full-speed creation and crowded rotations at normal camera distance, refine stage transitions and class action silhouettes against the latest footage. Authored appearance variety, final environment/character art, group combat and complete reference parity remain open; models/faces were not edited in this pass.

Class entrance and hostile casting checkpoint (2026-11-10): the four focused classes now perform a delayed, once-only creation entrance with shared runtime action/audio/VFX and inspection/focus cancellation. Wraith/boss preparation follows the existing animated palm landmarks; lance/execution snapshot that origin and discharge visibly on the accepted hit frame. Ground-warning priority and budgets remain intact. See `docs/learning-material-reference-pass.md`. Next: accept class entrance timing and hostile charge/contact continuity in live near/side/far views; extend authored choreography and combat silhouettes using that evidence. These runtime changes do not close reference fidelity or replace authored race/sex/appearance work.

Compact creation and holy-flight checkpoint (2026-11-10): the creation stage now uses an equipment/view dock below the actor with delayed mouse/keyboard hints and eased arrow rotation. Combat utility shortcuts and talent notification move to the lower-right edge, leaving the cast/spell area open. Priest basic, heavy, Absolution, Guiding light and Sanctuary flight forms use bounded luminous paths with accepted timing. See `docs/learning-material-reference-pass.md`. Next: accept the four-class stage and crowded fight at normal camera distance; improve authored showcase choreography and contact-to-recovery silhouettes. Full reference combat/UI fidelity, race/sex support and final environment art remain open.

Creation/PvE follow-up (2026-11-06): existing-equipment wardrobe previews and a repeatable, audible four-action class showcase now extend the new creation stage. Native suspension cancels previews even when the window loop stops game updates. Arcane prism gains a distinct refracting core/trail/contact, and combat numbers gain stable event identity, separated paths, outline and smooth decay. See `docs/learning-material-reference-pass.md`. Next: review stage/crowded-pull playback and mix in live play, refine ability-specific combat silhouettes and compact creation controls, then additional authored showcase choreography. Wardrobe uses existing pieces only; authored race/sex/appearance options and full reference fidelity remain open.

New-reference character-stage checkpoint (2026-11-06): reviewed sampled creation/PvE footage in `D:/assets/learning_material`, prioritizing `character_creating.mp4`. Open stage composition, edge class/identity rails, drag rotation, smooth wheel zoom, runtime weapon auditions and opt-in portrait VFX now replace the old boxed creation view. Fourteen existing Warrior/Mage/Scout arts can be previewed; other classes retain seven. Combat casts gain real release/interruption receipts and their unique icons. See `docs/learning-material-reference-pass.md`. Equipment-tier previews are implemented in the follow-up above. Next: visually accept creation transitions and crowded-combat readability against the new recordings, then authored showcase choreography. Race/sex options require actual authored support; frozen facial data is preserved. Full combat, raid and interface reference parity remains open.

Four-class target-response checkpoint (2026-11-06): class-specific, directional contact recoil now reaches humanoids, creatures and reactive training posts. Bow tension/contact, frost fracture and arcane pressure have revised modeled timbres; heavy Priest contact gains open volumetric gold vanes. Takeoff retains the departing grounded pelvis constraint instead of snapping upright. See `docs/four-class-combat-audio.md`. Next: judge the before/after audition and full rotations with music and hostile warnings, review target reactions from front/rear/side, and refine authored class action variety. These are bounded presentation changes; encounter balance, full production animation and reference fidelity remain open.

Four-class combat-presence checkpoint (2026-11-06): quiet audio tails no longer suppress subsequent impacts at their former onset peak; all takes have bounded native-cursor envelope metadata. Wide Warrior cuts, Scout string-arm follow-through and staggered multi-arrow presentation now distinguish physical actions. Mage primary impacts have textured pressure volume; heavy Priest projectiles have a tapered lance. See `docs/four-class-combat-audio.md`. Next: accept repeated-rotation mix and crowded encounter readability in live play, including interrupted/reused audio voices, threat warnings and near/far cameras. Additional authored action variety and final reference fidelity remain open; retain the four-class focus.

Four-class release/variation checkpoint (2026-11-05): ordinary Mage projectiles and socket flashes now have stronger material silhouettes; Thermal rupture adds opposing hot/cold lobes. Priest preparation, paired projectile tails and continuous healing arches strengthen the sacred presentation. Warrior Reverse cut reverses the actual weapon-arm stroke at the original contact time. Composite sounds now alternate cached takes; Warrior/Scout protection no longer shares a magical ward cue. See `docs/four-class-combat-audio.md`. Next: repeated-rotation listening and crowded encounter acceptance at normal camera distance, including telegraph visibility and Warrior backhand transitions; keep work focused on these four classes. Final authored action variety, vocal-set variety and reference fidelity remain open.

Four-class signature checkpoint (2026-11-05): distinct meteor, ground fire, ice fracture, Sanctuary and Absolution shapes now complement the material effects; Fanned arrows has an actual five-arrow visual spread. Six stronger ability-specific acoustic composites and blended body accents are implemented. Priest's scepter now reaches a separate one-handed cast gesture instead of bypassing the new action controller. One primary contact owns each large area spectacle/sound. See `docs/four-class-combat-audio.md`. Next: repeated-rotation listening and dense encounter readability/balance for Warrior, Mage, Scout and Priest, then authored class-specific clip acceptance. Keep the existing icons and frozen faces; do not broaden the class roster before these four are accepted. Unshadowed light leakage and final reference fidelity remain open.

Four-class impact/cadence checkpoint (2026-11-05): Warrior/Scout now have layered chest/pelvis weight transfer; offensive technique buffering connects attacks for all four focused classes. Six differentiated bow/frost/arcane/holy sounds and warning/impact voice priority extend the recorded bank. Mage/Priest spell phases illuminate nearby receivers through a four-light pool, preserving UI and frozen facial shading. See `docs/four-class-combat-audio.md`. Next: listen to repeated rotations in dense fights; review wall leakage from these unshadowed lights and crowded-effect readability before raising their scale or budget. Full light occlusion, final choreography and reference fidelity remain open. Keep Warrior, Mage, Scout and Priest as the active scope.

Recorded audio checkpoint (2026-11-05): the four focused classes now use 51 recorded/processed variations, including short human efforts, bow/footsteps, fire textures and organ/bell treatment. Three full orchestral/choral pieces replace normal menu/world/combat synthesis with compact native ADPCM resources. See `assets/audio/CREDITS.md`. Heavy Mage/Priest contacts gain stronger material forms; frost/arcane no longer inherit the redundant orange overlay. Next: repeated-cast listening, quiet/loud playback and crowded-pull acceptance; refine remaining modeled bow draw/impact, frost/arcane and timber layers using that evidence. The effort bank is currently male-only. Keep focus on these four classes. Production choreography and reference fidelity remain open.

Four-class acoustic/combat checkpoint (2026-11-05): Warrior, Mage, Scout and Priest now have focused preparation/release/contact sound routing, new original physical/elemental/choral synthesis, revised surface footsteps and separate character-menu/exploration scores. Mage and Priest contacts are larger and class-specific. Timely Warrior protection, Mage element combinations, actual Scout retreats and completed Priest healing create distinct short combat opportunities with localized HUD feedback. See `docs/four-class-combat-audio.md`. Next: repeated-combat listening on speakers/headphones, dense-pull VFX readability and balance of these four kits. Recorded acoustic libraries, final score production and reference fidelity remain open; expand other classes only after this focused acceptance.

Casting/recovery checkpoint (2026-11-05): offensive preparation now gathers class material into solved hand/weapon sockets; strong Mage casts gain restrained terrain seals and rising bands, while Scout keeps physical aiming cues. All eleven class recovery/protection completions have distinct attached pulses, including gold fans, ice plates, repair sparks, nature strands and successive Bard waves. Pulses follow movement, respect equipped hand frames and disappear on death/load; timed completion preserves sub-frame visual age. See `docs/casting-and-recovery-effects.md`. Next: full-speed dense-pull and slope/camera acceptance of the combined charge/release/status pipeline, then authored enemy hand/muzzle release synchronization. Reference parity and final animation/art acceptance remain open.

Projectile/release checkpoint (2026-11-05): Mage launch seals and world-length elemental wakes, physical Scout arrows, oriented Warrior cuts/metal fragments, and distinct Doomquake/Tempest/Execution/Lance releases replace the weakest generic strips/rings. Creature projectile and hit heights now agree. Hostile contacts precede cosmetics and use reduced detail in groups; see `docs/combat-release-effects.md`. Next: manual dense-pull and near/side/far terrain acceptance, then broader class channel/recovery and authored enemy release synchronization. This improves the visible release phase; it does not close reference fidelity or final encounter balance.

Sustained spell-state checkpoint (2026-11-05): defensive panels, frost vapor/crystals, Scout bindings/evasion, creature-height stun cues and exposed-target marks now use a bounded identity-based presentation cache with onset/removal envelopes. Practice dummies receive their actual control visuals. Frost bloom has a richer low field with a shared simulation/render radius. Hostile danger borders now precede cosmetics, with stable threat/time priority and adaptive contour detail; caster charge layers remain inside the accepted attack geometry. See `docs/sustained-spell-effects.md`. Next: manual dense-pull/boss readability and sustained-state acceptance in the recorded camera views, then broader class-specific channel/recovery and enemy release treatments. This closes generic green frost roots and absent dummy controls, not full reference fidelity or encounter balance.

Textured combat effects checkpoint (2026-11-05): eight original material tiles now support layered flame, smoke, dust, ice, arcane contacts and weapon slashes in the native renderer. Fire retains its color through sorted alpha bodies; soft depth intersections remove hard cloud cuts at walls/terrain. Warrior, Mage and Scout have separate preparation/projectile/contact/residue treatments, and enemy charges/area attacks gain bounded dust. Slow projectiles now retain their effect for the accepted flight duration. Native equal-time, depth, lifetime and actual combat checks pass; six simultaneous mixed contacts stay within the existing 6,144-vertex ceiling. See `docs/textured-combat-effects.md`. Next: live boss-pull readability and camera-distance acceptance, then sustained/status-specific effects and further authored action integration. This does not close reference parity or the remaining environment/character milestones.

Spell identity and combat-chain checkpoint (2026-11-04): two original painted atlases now give all 98 available active class abilities their own artwork. Action-row icons can be removed by right-click or a deliberate world drop and restored from N; fresh defaults contain no repeated bindings. Warrior, Mage and Scout each gain a second basic attack, a level-3 link and a level-4 finisher, with target-bound contact chains, class-specific payoffs and distinct projectile/preparation/contact effects. Existing layouts migrate without automatic rebinding; save version 23 retains new cooldowns. See `docs/spell-chains-and-art.md`. Next: manual full-pull/boss balance for the new alternatives, recognition at small icon sizes, passive talent artwork and broader class-specific authored action clips. This closes the shared active-spell-thumbnail gap; it does not complete full reference art or encounter balance.

Combat readability checkpoint (2026-11-02): reference-sized player/target frames now integrate the class reserve and place statuses below the meters. A compact clickable objective tracker leaves more world visible. Bounded, overlap-aware nameplates expose nearby enemy health and casts; camera-depth body picking fixes selection from the opposite camera angle. Player cast bars use actual preparation clocks, and hand/weapon preparation follows rendered facing, with distinct fire/frost/arcane forms. See `docs/combat-readability.md`. Next: original portrait/icon art, denser functional career layouts and authored class attack acceptance, alongside the existing terrain/site composition and three-class balance work. This is a visible combat-presentation pass, not completed reference parity or a model replacement.

Creature contact checkpoint (2026-11-01): all 36 existing combat wolves/boars now have four independent terrain contacts, planted stance anchors and idle turn steps. Frostfang uses bounded two-link leg correction; Thornback keeps its accepted one-bone legs with limited rotation/reach. Quiet sniff/look/ear/tail beats yield to combat. Twelve species/surface sound cues and a bounded 64-print ground pass follow actual contacts. See `docs/creature-ground-contact.md`. Next: manual chase/turn/attack checks across the six districts, especially steep grades and the boar's limited rig; then further motion tuning within the preserved models. This runtime pass adds no models, quests or population and does not complete authored species attacks.

Model/code binding checkpoint (2026-11-01): per-entity presentation survives roster changes without resetting the player, camera, effects or audio; respawn and loaded windups restore coherent actor state. Wolves use existing clip stride/duration metadata, beasts gain damped slope support and body recoil, and all fifteen additional residents respond to nearby dialogue. Death retains its outgoing clip/gesture clock. No model/weight/clip regeneration is part of this pass. See `docs/model-code-binding.md`. Next: full four-paw terrain IK, authored species attacks and manual contact/rig review; root support alone does not finish foot placement or production animation.

Populated frontier checkpoint (2026-10-31): six independent local commissions and six new residents expand the game to 24 assignments and 17 friendly contacts/services. Thirty-six persistent combat wolves/boars (six elites) now inhabit six districts, with real bite/rush contacts, counterplay, finite rewards and distant respawn. Twelve buildings, 105 trees and 186 authored prop placements fill their yards and hunting grounds. Journal tabs, tracking, !/? markers, Russian prose and save version 22 connect the content. See `docs/populated-frontier.md`. Next: manually balance normal-health pulls/travel for Warrior/Mage/Scout, diversify district layouts, add slope-aware creature feet and authored species attack/audio clips. World bounds remain 240 x 256 m; this density pass does not close final environment-art acceptance.

Veteran replay and tactical areas checkpoint (2026-10-31): Radan, Ilar and Vesna can restart their completed encounters without changing campaign progress or granting rewards. A live report tracks objective time, damage, absorption and interrupts; loading exits the transient replay while retaining actual resource costs. Warrior group sweeps build a capped guard, Mage Frost bloom leaves a five-second slowing field, and Scout Piercing shot penetrates a narrow line behind its committed target. Three staging shelters gain standards/charcoal details, and quest dialogue shows real wave/site/sentry counts. See `docs/veteran-rehearsals.md`. Next: use these accessible replays for full manual three-class balance, then slope-aware gait, broader authored site composition and new narrative objectives. Eighteen campaign assignments, map dimensions and the level-ten cap remain unchanged; reference-level art and encounter balance are still open.

Iron court and class counterplay checkpoint (2026-10-31): the final southern assignment now requires five sentries, three interruptible seal channels and an initially warded Iron Regent. Warrior/Mage/Scout receive different reactive control rewards and consumable finisher setups, with real recovery-window tests and a prepared-combo HUD hint. Nine authored outbuildings/towers, additional groves, service yards, foundation detail and regional haze develop existing districts. Terrain grades and nearby foundation levels are reconciled; camera focus inside foliage no longer causes immediate crown retraction. Save version 21 migrates older progress. See `docs/iron-court-and-class-combos.md`. Next: manual full-encounter balance across all three classes, denser authored environment/material composition, slope-aware gait, and a reward-free replay route for completed campaign encounters. The six-actor diagnostic workload is available; it does not replace live combat or long-session profiling.

Southern province checkpoint (2026-10-30): playable bounds are now 240 x 256 m, with three new contacts and supply-recovery / three-wave beacon / iron-court assignments (eighteen total). Warrior, Mage and Scout have level-6 control and level-10 full-reserve disciplines, eleven-card spell rails, and separate contact effects. The journal fits eighteen chapters, ritual progress is visible, and terrain shelter uses the existing surface texture. See `docs/southern-province.md`. Next: real pull/boss balance across the three kits, more authored location composition, slope-aware gait/steep-ground rules and a six-enemy performance workload. Existing icon foundations and animation clips remain reused; this does not close the reference-art milestone.

Highlands checkpoint (2026-10-30): the playable heightfield milestone is implemented across traversal, camera, feet, rendering, effects and map UI. Three remote districts, three new quest contacts, signal/archive/gate assignments and six-enemy chapters expand the campaign to fifteen assignments. Warrior/Mage/Scout now have level-5/8 active disciplines and nine-card spell rails. See `docs/highlands-expeditions.md`. Next: live balance/pull testing across all three classes, slope-aware enemy foot articulation and steep-ground movement, a six-enemy performance scenario, richer region composition and separate authored spell icons. The settlement centre intentionally remains flat, encounters are still chapter-based, and this does not complete realistic art or reference parity. Preserve the separate authored-character/animation workstream.

Anatomical body checkpoint (2026-10-29): a connected torso/pelvis/limb mesh from the preserved anatomy study now replaces the procedural body in every player view. Three embedded LODs use offline four-influence weights on the existing presentation rig. Corrected head height, stable garment seams and mandatory undergarment coverage preserve equipment changes. See `docs/authored-player-body.md` and manual 291. Next: authored hands/feet (the legacy bare-foot shape is still boot-like), fitted separate garments/materials and corrective weights; then full 26-joint skeleton/class combat clips and playable terrain relief. This body bridge does not finish production art or reference parity.

Anatomical head checkpoint (2026-10-29): playable faces now use the preserved local anatomical study, with actual jaw/lip/nose/ear geometry, fitted scalp, source-aligned eyes and GPU eyelid/small expression deformation. Complexion, hair color, head tracking and helmets remain connected in world/creation/roster/inventory. The original study is preserved under Git LFS; bounded native exports and provenance are tracked. See `docs/authored-player-head.md` and manual check 290. Next: full authored torso/limbs and garment fitting, skin weights/26-joint rig and class-specific action clips, then playable terrain relief. A realistic head on the existing presentation body does not close the full character-art milestone.

Authored locomotion checkpoint (2026-10-28): the player now blends eight directional Blender walk/run tracks plus authored start/stop motion, with contact-preserving swing-height retargeting. Sub-tick foot evaluation fixes a high-refresh pose staircase found during integration. Existing class weapons, equipment, combat timing and saves remain intact. Release/Debug checks and native comparisons are documented in `docs/authored-player-locomotion.md`; perform manual check 289. Continue authored body/material adoption and class-specific weapon/casting/turn clips, followed by playable terrain relief. These imported targets do not complete the full Blender skeleton or reference-level character art.

Reference/UI correction (2026-10-27): the N window now follows the recorded career screen's left ability rail and three simultaneous discipline fields, with all eighteen implemented talents visible and complete translated inspection text. This establishes the information structure, not the reference's dense grids or artwork. Prioritize authored body/action integration, playable terrain relief and distinct icon/material art next; do not substitute repeated frame recoloring for these visible gaps. Evidence and outstanding acceptance are in `docs/video-reference-graphics-ui.md`.

Guardian shoulder motion checkpoint (2026-10-26): arm-aware bounded hinges now replace rigid torso following for the authored shoulders. Continue full authored body/26-joint palette and clip integration; chest/fauld remain torso-bound and individual lames are not simulated. Validate overhead/reach/shield silhouettes in live play (manual 288).

Guardian set checkpoint (2026-10-26): authored chest, independent shoulders and waist plates now replace corresponding procedural pieces. Keep gear-slot ownership during further body adoption; reward chest fallback no longer restores removed Warrior shoulders. Next: body/rig integration and arm-aware articulation for the imported plates, with full-class customization preserved. Current equipment is rigidly attached to the existing torso pose.

Authored player adoption (2026-10-26): Warrior chest geometry now comes from collection03 Dawnwarden, retaining chest removal, class identity and torso motion. Continue bounded exports of the newer authored body and gear, then extend the native skin palette/mesh path for its 26-joint rig. Existing motion GLBs contain animation only; they are not ready-to-render characters. Preserve source hashes and keep class customization/removable equipment throughout adoption.

Entrance UI hierarchy follow-up (2026-10-26): quiet inset rows and consolidated stats now reduce competing gold frames. Selection, focus, pressing and page reveal remain distinct; launcher animation advances using elapsed time. Next visual improvement must address the hero's authored anatomy, clothing and materials rather than continuing to change only interface borders.

Environment/entrance checkpoint (2026-10-26): authored pine shoots, building palette isolation and peeling foundation plaster are integrated; accepted Blender source matches runtime exports. Launcher and creation screens gain quieter bronze emphasis and ambient light without additional art textures. Next large environment step is still navigable terrain height and site composition; UI refinement does not replace the procedural player mesh with production character art. See docs/blender-assets.md and manual checks 283–284.

Localization (2026-10-27): full quest prose, eleven class kits, UI and native launcher/loading/error captions are translated; Russian names support actual keyboard text input and UTF-8 saves. Keep the source-coverage audit and complete-message catalog current, then inspect grammar and layout in native captures after text changes. See `docs/localization.md`. Technical diagnostics and user nicknames remain distinct from translated player prose.

Landscape composition follow-up (2026-10-26): rounded wooded ridge silhouettes now replace distant square platforms; grass is clustered and plaster/canvas are more subdued. See docs/environment-art-direction.md and manual check 281. Next substantial step remains playable elevation integrated with collision, navigation, feet/camera and saved positions; current peripheral ridges are decorative. Authored pine branch silhouettes and building texture fidelity still need improvement.


Target presentation and practice (2026-10-26): model-based HUD portraits, friendly resident/keeper/quartermaster selection and immortal 200 HP practice dummies with 200 HP/s regeneration are implemented. Left-click bodies or names; Tab retains hostile cycling. Complete manual check 280 for overlap/occlusion, all class spells and portrait readability. Future portrait fidelity should follow authored character/material improvements rather than unrelated placeholder icons.


Dawnwatch environment direction (2026-10-26): implemented broken heath/earth ground, subdued foliage and roof weathering, clearer near-ground air and nine wooded rocky peripheral outcrops using existing authored trees. See docs/environment-art-direction.md and manual check 279. This is a material/composition pass, not finished realistic terrain: prioritize coordinated heightfield/collision/navigation, authored foliage silhouettes and architecture materials next.


Authored defeat presentation (2026-10-26): skeleton/orc/revenant enemies now collapse and retain their actual model until looted, replacing instant loot-bag substitution. Outgoing poses blend away; loaded dead enemies start settled. Native color/shadow and gameplay loot/load tests pass in Release. Continue manual check 278 for ground/wall clearance; authored death clips and obstacle-aware corpse placement remain future refinements.

Authored enemy action bridge (2026-10-26): the Blender enemy renderer now receives existing smoothed torso/arm action channels and directional hit responses, with inherited shoulder transforms and shared shadow deformation. This restores casting/boss gesture information lost by the earlier basic-swing integration. Continue manual check 277, authored skeletons/weights and actual Blender clip export; the runtime adapter does not complete those animation milestones.

Living Blender wildlife (2026-10-26): Frostfang and Thornback now rest, roam, watch approaching players, flee and return to their habitats. Map clearance, gradual acceleration/turning and distance-driven gait replace fixed decorative placement. Continue manual check 276, authored quadruped clips/foot planting and richer species interactions; they remain ambient non-combat creatures. Playable-character rigs and equipment integration remain the larger art priority.

User asset direction (2026-10-26): use all thirteen user-created Blender models from `assets/authored/collection01.blend` as the foundation for future art work. The current source assigns every model a world role; see `docs/blender-assets.md` for the inventory. Prioritize authored character rigging/action export, material fidelity and equipment-compatible playable-character adoption. Preserve the editable collection and compare its local authoring copy before regeneration; new primitive substitutes must not displace these assets.

Class-selection usability slice (2026-10-26): creation now exposes an overview, seven selectable battle arts with isolated pose previews and descriptions, and three browsable talent paths containing all eighteen existing nodes. This makes class differences inspectable before creation; it does not add spells, allocate talents or complete the character-art milestone. Continue manual acceptance 275, authored anatomy/animation and coherent class silhouettes. Preserve the concurrent authored-asset integration as a separate workstream.

Visible character slice (2026-10-26): the Warrior now has a fitted guard harness, articulated waist/limb plates, padded underlayers, split tabard, rust-red crested mantle, redesigned sword fittings and less oversized head proportions. Shared hair/scalp intersections found in rear captures are fixed. Before/after views use identical cameras and lighting; see docs/guard-visual-overhaul.md. Continue with live check 274 and production-quality anatomy/surface art, then equally coherent class silhouettes. Future visual milestones require inspected before/after evidence; small controller/HUD refinements must not stand in for these major art deliverables.

Action momentum checkpoint (2026-10-26): cancelled/replaced class gestures retain outgoing pose velocity and settle through a 160 ms inertial offset instead of freezing before fading. The destination action keeps its accepted clock. Continue live interruption/replacement acceptance (manual 273) and authored whole-body clips; this improves the procedural controller rather than completing the reference animation library.

Directional combat HUD checkpoint (2026-10-26): accepted player damage now produces brief camera-relative crimson crescents, with six bounded world-space directions and simulation-owned expiry. Circular/annular enemy hits now report actual caster-to-player direction instead of the caster's forward angle. Continue live combat readability and motion acceptance (manual 272); this is an encounter-feedback addition, not a claim that the recorded reference uses this exact widget. Character assets, authored motion and broader interface artwork remain open.

Crowd movement checkpoint (2026-10-26): enemy pursuit and ranged retreat now probe around living neighbours before moving, with swept 0.9 m spacing and static-world clearance. Overlap recovery no longer pushes rooted, stunned or casting actors; only movable neighbours resolve an overlap. Continue live crowded-corner and encounter acceptance (manual 271), authored locomotion and the larger character/art milestones. This is bounded local avoidance, not a formation planner or large-scale MMO crowd solver.

Directional impact checkpoint (2026-10-26): player/enemy hit presentation now adds signed shoulder roll/twist from accepted contact direction. Repeated contacts carry the previous response through onset; existing recoil, limb IK and combat clocks remain intact. Continue authored whole-body hit/recovery clips and live motion acceptance; this is a bounded procedural layer, not a replacement animation library.

Incoming-caster selection checkpoint (2026-10-26): combat warning rows now select their caster through an identity-based command, with hover/selection feedback and active-cast/range/line-of-sight revalidation. This connects encounter readability to interruption decisions without changing attack clocks. Continue live overlap/input acceptance and the larger R2/R3/R5 character, animation and artwork milestones.

Combat health feedback checkpoint (2026-10-25): player/target health bars retain a short amber damage trail while the main fill and numeric values update immediately. Healing, target changes, death, long hidden-HUD gaps and gameplay resets discard stale history. Incoming warnings move below the sparring score/report panel. Continue live readability checks and the broader authored-character/UI artwork milestones; this is presentation feedback, not reference-level art completion.

Ranged tactics checkpoint (2026-10-25): Veil Hunters now regain space during recovery with target-facing back/side steps, bounded local obstacle probes and root/snare handling. They remain catchable and stop for committed casts; this advances R3/R6 movement/combat distinction. Continue live class/build balance, authored enemy silhouettes and additional encounter objectives. Manual check 267 covers pursuit, corners and cast transitions.

Enemy anticipation checkpoint (2026-10-25): spatial attack-onset sound now complements ground warnings and the incoming-cast HUD, with a separate boss timbre. One-shot timing, save/load and bounded PCM checks pass in Release/Debug. Continue class/creature-specific sound identities and live mix acceptance alongside authored animation and asset production; these synthesized accents do not establish recorded-orchestral or reference-game audio quality.

Encounter presentation checkpoint (2026-10-25): incoming casts now appear independently of target selection, with bounded earliest-release ordering, visibility filtering and current-position counterplay. The three boss attacks have distinct additive preparation/recovery gestures on the existing rig. Manual check 265 covers live overlapping-cast readability and motion. Continue original boss assets, authored animation variety, encounter objectives and class-by-class balance; this pass does not establish visual parity with the recorded reference.

Turn-motion checkpoint (2026-10-25): shared torso lag and travelling turn lean now connect pivot/strafe transitions without changing gameplay facing. Release animation/contact checks pass; manual check 264 covers subjective turn response and weapon/shoulder clearance. Continue authored movement variety and character asset work; this is an additive motion refinement, not a replacement animation library.

Boss rotation checkpoint (2026-10-25): Doomquake / uninterruptible Iron Tempest / Execution Line require inward, outward and lateral repositioning. Rotation state survives version-18 saves, with legacy migration. Continue class-by-class live balancing and differentiated named-boss rotations, adds/objectives and original boss assets; current bosses share the same three-move sequence. Manual check 263 covers timing/readability and death/leash/save lifecycle.

Combat-motion checkpoint (2026-10-25): event-driven enemy recovery, class-specific enemy gestures, melee body-weight transfer and frozen-pose cancellation settling are implemented. Release contact/rig/animation/campaign checks pass. Reference review still shows substantial gaps in anatomy, authored equipment, animation variety and environment assets; retain those as distinct production work rather than claiming parity from procedural gesture changes. Next live acceptance: manual check 262, then multi-ability encounter choreography and class/build tuning.

Enemy combat checkpoint (2026-10-25): implemented ranged lance, broad cleave and frontier boss Doomquake/enrage with matching warning geometry, cast instructions and impact effects. Campaign progression and targeted Release/Debug regressions pass. Next: live class/build difficulty tuning, multi-ability boss rotations and authored boss silhouettes; do not treat higher health/damage alone as encounter depth. See docs/enemy-encounters.md and manual check 261.

Motion checkpoint (2026-10-25): velocity-continuous directional blends now serve player and enemies; enemy poses use actual travel direction and acceleration for side/back steps, braking lean and banking. Automated continuity/contact/combat checks pass in Release. Next motion acceptance should inspect pursuit around corners and rapid player strafing in manual check 260; authored class-specific animation silhouettes remain separate work.

Character material checkpoint (2026-10-25): differentiated skin/cloth light response and brushed-metal/polished-leather roughness are implemented using existing material layers. Continue authored character forms, skin/clothing textures and lighting acceptance; these modest material changes do not replace the remaining model work. Manual check 259 covers close-up highlights and shadow behavior.

Foliage checkpoint (2026-10-25): fuller leaf silhouettes, shallow curvature, pigment/cuticle variation and varied crown proportions are implemented within the existing shared mesh budget. Close-up and world captures expose remaining procedural limitations; continue branch structure, foliage distribution and authored character/surface detail rather than indiscriminate polygon growth. Manual check 258 covers camera motion and distant readability.

Inventory/atlas reference checkpoint (2026-10-25): actual worn-item comparison, matching gear-slot highlighting, atlas assignment navigation and readable enemy cast/health feedback are implemented. Release/Debug interface, inventory and trade checks pass. Continue manual check 257 and the larger remaining reference gaps: original icon artwork, character assets, detailed motion and utility-rail composition. See docs/video-reference-graphics-ui.md for inspected timestamps and scope.

Recorded-reference action deck checkpoint (2026-10-25): two functional spell rows, Ctrl+1–0 routing, cross-row/spellbook assignment and HOTBARS 1–4 migration are implemented. Release/Debug UI regression checks pass; manual check 256 remains for live acceptance. Continue reference work with distinctive spell artwork, utility-rail composition, character/armor assets and motion choreography; the recorded map/inventory/settings composition is reviewed but not yet reproduced in full. Evidence and scope: docs/video-reference-graphics-ui.md.

Graphics/reference checkpoint (2026-10-25): GGX material response, filtered roughness, finer ground relief and simultaneous live status strips are implemented and tested. Next realism priorities are character/armor forms and surface art, foliage/environment composition, and longer reference-based motion validation; additional polygons alone do not resolve those gaps. See docs/video-reference-graphics-ui.md for sampled recording evidence, remaining interface differences and verification limits. Manual check 255 covers moving highlights and live status feedback.

Soundtrack checkpoint (2026-10-25): refined procedural melodic phrasing, harp accompaniment, percussion accents and smoothed score gain without growing the PCM bank. Release/Debug audio tests pass. Listening acceptance remains open; full Debug game needs relinking after its running process exits. See docs/sound-design.md and manual check 254.

Talent UI checkpoint (2026-10-25): clickable parent requirements connect talent inspection, draft labels use planned prerequisites, and active-page markers clarify navigation. Three-resolution prerequisite input/capture coverage is in place. Continue R5 live build readability acceptance (manual check 253).

Combat HUD checkpoint (2026-10-25): active spell names now match techniques/signatures/setups instead of falling back to basic/heavy labels. Cast bars show phase, remaining time and contact mark with fitted columns; recovery casts share the layout. Continue R5 live combat readability acceptance (manual check 252).

Quest dialogue UI checkpoint (2026-10-25): reading and objective progress are visible, completed/ready stages have accent cues, and reward/status labels fit their cards. Continue R5 live readability acceptance (manual check 251).

Character sheet UI checkpoint (2026-10-25): live stat explanations clarify base damage versus conditional effects and flat armor reduction. A direct talent shortcut connects equipment inspection to build planning. Scaled capture/input tests cover five stat cards. Continue R5 live readability acceptance (manual check 250).

Atlas UI checkpoint (2026-10-25): map hover now previews area, distance and waypoint validity with an ink reticle; a separate destination card keeps the active marker readable. Three-resolution hover/capture checks preserve existing map interaction. Continue R5 live readability acceptance (manual check 249).

Merchant UI checkpoint (2026-10-25): offer stock/availability is clearer, long labels fit card bounds, and buyback supports full item comparison tooltips with held counts and reclaim status. Three-resolution input/capture coverage and Release/Debug trading checks pass. Continue R5 live readability acceptance (manual check 248).

Menu UI checkpoint (2026-10-25): Escape now has direct segmented volume selection, mute feedback and navigation shortcuts. Scaled pointer and game-level mixer checks cover the new controls. Continue R5 live readability and audible acceptance (manual check 247).

Journal UI checkpoint (2026-10-25): chapters are browsable with parchment selection, explicit locked/completed states, reward history and current-objective navigation. Three-size capture/input coverage is in place. Continue R5 live readability acceptance, including journal check 246.

Spell UI checkpoint (2026-10-25): action-bar tooltips now show artwork, actual binding, spell category, numeric effect, description, cooldown/range and live readiness reason. Combat placement clears the health frames. Spellbook cards display cooldown sweeps/countdowns and hover emphasis; long spell names and item stats fit their columns, and comparison rows have a clearer background. Continue R5 live readability acceptance.

Weapon-path/armor checkpoint (2026-10-25): mace and cleaver attacks now use distinct solved hand paths and weapon directions; shaped plate pauldrons replace rounded shoulder forms for plate classes. Hair has a dedicated strand material. Contact clocks and equipment ownership remain intact. Continue R2 authored hero and R3 live movement acceptance; see docs/character-material-motion.md.

Anatomy/leather/settling checkpoint (2026-10-25): directional muscle contours refine the existing weighted body across LODs; a dedicated packed leather layer separates hide fittings, boots and gloves from cloth. Class-specific post-release balance and a smoother cancellation fade advance R3/R5. Authored hero production and live visual/motion acceptance remain outstanding; see docs/character-material-motion.md.

UI readability checkpoint (2026-10-25): quieter antique panel interiors, beveled button feedback, selected-item/active-navigation markers, bag capacity meter and fitted currency text improve the existing interface. Spellbook cards/icons are larger; hotbar readiness has an explicit edge indicator and newer attack tooltips show range. Continue R5 live readability/accessibility acceptance; no new artwork download or input ownership changes.

Character material/action checkpoint (2026-10-25): fitted helmet geometry with attachment LOD, curved coat hems, packed cloth/skin/metal surface refinements and class-specific technique/signature/setup pose paths advance R3/R5. See docs/character-material-motion.md. R2 production hero, authored clothing textures and live motion acceptance remain open.

Setup/coat checkpoint (2026-10-25): seven class arts now include a mobile basic-clock setup attack with distinct reserve/control payoff; N supports two spell rows. Added split articulated cloth coat panels and a directional reversal catch. Save 17/hotbar 4 migrate older records. See docs/class-openings.md. Continue R2 authored hero and R6 encounter/balance acceptance; these are bounded procedural improvements, not reference-level character production.

Signature/motion checkpoint (2026-10-25): six active actions per class now include a reserve-consuming signature with individual payoff. Directional starts/stops, weapon carrying posture and hair/boot detail advance R3/R5/R6. Validate live combat balance and motion; continue R2 authored hero work rather than treating procedural polish as reference-level character art. See docs/class-signatures.md.

Character pipeline checkpoint (2026-10-25): ten-joint imported GPU preview, CPU/GPU pose comparison and procedural silhouette refinement are available. Character creation exposes five arts and timed attack previews. Next: author one coherent hero with suitable topology/materials and a larger skeleton contract; the hinge fixture and current procedural figure do not meet the reference art target. See docs/skeletal-assets.md.

Class technique/presentation checkpoint (2026-10-25): each class now has a fifth active action with its own tactical contact effect, separate cooldown and spellbook/hotbar route. Added technique gesture accents, cold Winter lance effects, torso garment closures/collar/rivets and a stationary-turn animation clock fix. Save version 15 and hotbar version 2 preserve older records. See [class techniques](docs/class-techniques.md). This advances R3/R5/R6; imported-hero GPU integration and authored anatomy remain open R2 work.

Mastery/response checkpoint (2026-10-23): eighteen class-named talents, two tree pages, editable custom drafts with explicit review/application, additional cooldown/cast previews, and save-version-14 migration are implemented. Capstones affect empowered contact, completed mobility and healing overflow. Basic/heavy input buffering, class recovery gestures, guard/evasion visuals, readiness/cancellation cues and front-end hover/page feedback extend R3/R5/R6. See [mastery and response](docs/mastery-and-response.md). This is not completion of all milestones: prioritize an authored playable hero and GPU asset integration next, then traversal and a larger active spell library. Keep the verified combat/build contracts while adding content.

Combat/live-interface checkpoint (2026-10-23): implemented Esc-only local movement capture, ten draggable per-class action slots with conflict-safe persistence, timed recovery casting, differentiated defenses and baseline heavy control effects, hover/press/tooltip feedback, slower class action clocks, gathering/impact effects and revised synthesized cues. See [combat controls](docs/combat-controls.md). R3/R5/R6 are advanced but not complete: four actions per class, existing icon art/procedural rig and subjective animation/audio acceptance remain limitations.

## Current research-led priorities — 2026-10-23

See [RPG development research](docs/rpg-development-research.md) for the source register, current gaps, dependencies and acceptance criteria. These are planned milestones, not completed features. This ordered section guides upcoming work; the entries below remain the chronological implementation history.

1. **R1 — Establish the quality baseline.** Capture a reproducible Release route through village, combat, heavy effects and UI; record frame-time distributions, CPU/GPU costs and memory with hardware/build metadata. Audit simulation timing and input latency before changing the clock. A 1080p/60 FPS target is provisional, not a measured achievement.
2. **R2 — Import one authored skinned hero.** Extend the existing offline asset pipeline with a bounded GLB/glTF subset, explicit coordinate/rig contracts and safe validation. Start with an original tiny rig fixture, then one humanoid/outfit/weapon. Reuse current skinning; do not rebuild it from scratch. No dependency or asset downloads are authorized by this plan.
3. **R3 — Ship a complete movement/action clip set.** Blend starts/stops/turns/directional travel/jump phases/attacks/recovery, preserve responsive interruption and reconcile feet/hands. Verify contact-event uniqueness, attachment alignment, frame-rate consistency and visual transitions. Keep movement simulation-owned initially.
4. **R4 — Add a terrain-aware traversal slice.** Shared ground height/normal/material/support queries, bounded step/slope handling, ledge/jump rules and compatible enemy navigation. Prove a small ramp/step/wall course before reshaping the island. R4 can proceed independently of R2 after R1, then integrate with R3.
5. **R5 — Finish one material and UI presentation slice.** Introduce validated UV/tangent/material color-space support with explicit budgets; finish one hero and route. Keep the current antique artwork while unifying text scaling, focus, input ownership and panel states across launcher/roster/game UI. Compare identical cameras and lighting.
6. **R6 — Deliver a coherent RPG encounter.** Deepen Warrior/Mage timing and distinct combat decisions, readable class effects, reviewed audio and one branching quest with save-safe consequences. Keep level ten and existing classes; prove quality before multiplying content.
7. **R7 — Expand verified content.** Apply proven asset/combat/quest contracts to the remaining classes and campaign, with performance and save-compatibility checks. Add narrowly useful authoring/debug tools as needed. Full editor development, advanced facial systems, large-world streaming and MMO networking remain later work.

Completion requires implementation, relevant regressions and visual/listening acceptance. This research pass changes documentation only; no new gameplay capability is claimed. Existing continuous meshes, procedural blending, class kits, UI artwork and campaign must be preserved. Future references below to missing systems should be interpreted against the current research inventory.

## Implementation history

Skin-palette validation fix (2026-10-23): reproduced acceptance of a projective CPU skin palette. DeformMesh now rejects non-affine, singular and reflected skin matrices, and uses affine point transforms without per-influence perspective division. Regression cases cover malformed palettes and tolerated homogeneous rounding without position drift. Five relevant checks pass in Debug and Release. This fixes the offline reference; the active procedural renderer is unchanged.

R2 mesh import (2026-10-23): added a single indexed skinned-mesh subset with four joint influences, validated geometry/weights, explicit skin-order IDs and reflected positions/normals/winding. Original animated strip and CPU deformation regressions cover neutral, fixed, mixed and fully weighted vertices plus nonuniform-scale normals. Inspector reports mesh counts and sampled deformation. DirectX integration, authored hero art and gameplay replacement remain open.

R2 animation-channel import (2026-10-23): GLB assets now carry named LINEAR translation/rotation/scale clips, with validated embedded FLOAT accessors and per-joint merging of independent timelines. Added original reproducible hinge-motion fixture, numerical pose regressions and inspector clip summaries. Static-only callers reject animated files rather than discarding motion. Mesh/weight import, GPU deformation and playable-character integration remain open; the current player is unchanged. See docs/skeletal-assets.md for budgets and unsupported interpolation modes.

R2 validation fixes (2026-10-23): reproduced and fixed clip interpolation bias from slightly non-unit quaternion endpoints, plus missing type validation for optional GLB metadata. Slerp now receives normalized endpoints; generator/skin-name fields reject non-string values. New regression cases failed before the fix and pass afterward. These affect the new offline skeletal path, not the currently active procedural character renderer.

R2 rig-only GLB import (2026-10-23): added a bounded, dependency-free reader for one TRS joint hierarchy and embedded FLOAT/MAT4 inverse binds, plus RigAssetInspector and an original two-joint GLB fixture. Preserves skin ordering and explicit/omitted bind semantics, converts handedness, and rejects unsupported fields/resources instead of silently losing data. See docs/skeletal-assets.md for the narrow supported subset. Meshes, animation-channel import and GPU character integration remain open; no visible hero replacement yet.

R2 skeletal foundation (2026-10-23): added an independent validated skeleton/clip CPU reference with hierarchy sorting, inverse bind construction, TRS interpolation and skin/normal matrices. Original hinge regressions cover deformation and invalid inputs. See [skeletal asset contract](docs/skeletal-assets.md). This is an R2 prerequisite: no glTF/GLB reader, imported hero, new GPU palette or visible character replacement yet. Current procedural rendering remains active.

R1 GPU sample correctness (2026-10-23): retain every completed query and tag its originating frame, excluding late warmup/previous-workload observations. Latest-value diagnostics follow frame age across ring wrap. Version-3 reports supersede earlier GPU distributions; regenerate comparisons. Targeted tests and benchmark runs pass; sparse sampling and outstanding final queries remain documented limitations.

R1 Full-HD checkpoint (2026-10-23): exact 1920x1080 render-buffer suite and four outside-timing reference captures are available through -BenchmarkSuite -Benchmark1080p. Desktop fitting cannot silently reduce the requested render resolution. Legacy 720p mode remains available. Scenario checks, capture inspection and targeted regressions passed; visible-window, audio/loading and input-latency acceptance remain open. See docs/performance-baseline.md.

R1 reporting checkpoint (2026-10-23): benchmark and workload reports now include p50/p95/p99/max and 60 Hz budget-exceedance counts, adapter/driver information, actual dimensions and explicit missing/sparse GPU observations. Suite reports distinguish their fixed input step from variable-dt gameplay. See [baseline and clock audit](docs/performance-baseline.md) for the first four-workload Release measurements and outstanding visible 1080p, audio/loading and latency acceptance. R1 remains partially complete; this is not an FPS improvement claim.

Load UI lifecycle repair (2026-10-23): successful snapshot restores clear inventory/merchant notices and the toast timer, preventing stale notifications and mouse blockers from entering a restored or different character session. A reproduced regression covers load followed by camera input over the former notice area. Manual check 221 covers live acceptance.

Terrain-query optimization (2026-10-23): reject distant trail bounds and skip already-saturated material channels before costly distance calculations. Shared surface weights remain exactly equal to the original implementation on 66,304 grid/boundary probes. Three Release runs reduce median CPU time for 1,060,864 surface queries from 249.075 to 67.926 ms (72.7%). This is an isolated query benchmark, not an FPS claim. No new allocations or visual-detail reductions.

HUD pointer repair (2026-10-23): added missing hit blockers for the expedition tracker, sparring status/report and inventory notification. Blockers follow visibility and tracker height; covered text no longer starts world camera gestures. Journal list titles fit the parchment column. Manual check 220 covers live mouse capture and expiration.

UI consistency repair (2026-10-23): corrected omitted class bonuses in weapon tooltips/shop previews. Centered labels and selected item/spell tooltip headings/actions now fit available widths, including long hero names in HUD/equipment banners. Eleven-class stat regression and small/normal/ultrawide captures cover the change; live readability is manual check 219.

Roster return repair (2026-10-23): returning to character selection retains the active class instead of resetting to Warrior. Shared roster paths remain independent of the selected profile. Successful snapshot loads clear stale menu notices, and keyboard saves update their result. Manual check 218 covers the repair.

Ground traction (2026-10-23): player acceleration, reversal and stopping now sample shared terrain coverage. Stone retains the existing response; dirt/grass use 90%/80% and the dock 95%, with continuous coverage/deck-edge blending. Top speed, jump trajectory, air steering and dash rules remain unchanged. This is a bounded locomotion-response model, not rigid-body friction or sloped terrain. Manual check 217 covers feel and transitions.

Surface movement audio (2026-10-23): stone, dirt, grass and timber footsteps/landings now use shared terrain coverage and dock bounds. Distance-driven cadence and accepted landing events select the current surface; six new samples keep total PCM under 4 MiB. See docs/sound-design.md and manual check 216. Per-boot contacts, recorded-quality foley and material-specific physical friction remain future work.

Character-menu return (2026-10-23): the live Esc menu now saves and returns to the existing character roster/creation wizard. Save failures keep the current session active; held input is isolated across both transition directions. Gameplay audio suspends in the roster using the existing engine lifecycle. Manual check 215 covers the round trip.

Regional ambience checkpoint (2026-10-23): village creaks/bell, open-ground wind/birds and astral harmonics now blend by position, with smooth transitions and combat ducking. Effects controls their volume. Total PCM is 3.81 MiB under the 4 MiB budget; three additional looping voices use startup-generated samples. See docs/sound-design.md and manual check 214. Listening acceptance, longer/less repetitive environmental variation, spatial emitters, occlusion and adaptive harmonic arrangements remain open.

Adaptive music checkpoint (2026-10-23): synchronized 80 BPM percussion fades into the existing score during accepted attacks or nearby pursuit, holds through short gaps, then releases smoothly. Music volume, death/load and suspension behavior are explicit. The sample bank remains below 4 MiB. See docs/sound-design.md and manual check 213. Regional ambience, adaptive harmonic arrangements, occlusion and surround placement remain open.

Spatial combat audio (2026-10-23): stereo enemy swings, target impacts and interruptions now follow their emitted world positions relative to player/camera, including playing tails. Smooth distance attenuation fades out by 18 m; local player feedback stays centered. The twelve-voice pool and PCM bank are unchanged. See docs/sound-design.md and manual check 212. Ambient soundscapes, wall occlusion, surround directionality and adaptive combat music remain open.

Mystic chronicle audio (2026-10-22): replaced the short pad/pluck soundtrack with an original 48-second layered minor-key score; added darker spell resonance, heavier physical contact and cloth/boot jump sound. Resident PCM is 2.80 MiB under a revised 4 MiB ceiling, with the same twelve effect voices. See docs/sound-design.md and manual check 211. Listening acceptance, recorded-quality instruments, stereo/spatial ambience and adaptive combat music remain future work.

Loading presentation and interface trim (2026-10-22): a native serif/bronze title card covers graphics initialization; the existing hall artwork then accompanies world setup, profile reading, audio preparation and entry into the world. Named stages use illuminated markers without invented percentage estimates or minimum delays. Shared window frames gain inset stitching and metal studs. Background streaming, animated asynchronous progress and new artwork remain separate work.

Character creation inspection (2026-10-22): direct complexion/hair/dye swatches, selected-color labels, a two-stage creation header, smoothly blended face close-up, class heavy-action preview and reset-view controls now extend the existing hall interface. Preview controls do not mutate the draft or publish saves. New body types, hair geometry styles and facial-shape editing remain open; this pass improves choosing and inspecting the current appearance options.

Movement and southern landscape (2026-10-22): planted reversal traction tapers with opposing momentum; horizontal collision integration uses steps no longer than 1/120 second while keeping ballistic landing timing. Seven southern trail segments, meadow grass/seed heads and coastal rock strata give the Windworn Meadow a connected walking route and distinct ground-cover treatment. Atlas and minimap share the trails. Terrain remains flat; true slopes, terrain-aware feet and new landmark architecture remain future work. Manual check 208 covers movement feel and landscape acceptance.

Class clothing fittings (2026-10-22): eleven original chest treatments, class shoulder caps/spines and selected belt tools/books/pipes now share the world/creation/roster/portrait renderer. Slot ownership controls removal and cloth accents follow dye selection. Existing skinned anatomy, stats and saves are retained. See docs/class-clothing.md and manual check 207. Next character work remains tailored garment meshes, longer deforming hems, class cloak/helmet designs and improved anatomy; this fitting pass does not complete production character art.

Navigation optimization and quest feedback (2026-10-22): reject distant obstacle bounds before sampled travel checks, preserving collision resolution. Isolated Release benchmarks reduce median travel-check CPU time by 82.8% and path generation by 87.3%; these are not gameplay FPS claims. Expanded-region victories now name the correct quest speaker, and partial squad defeats request the remaining enemies. See docs/graphics.md, progress.md and manual check 206.

Recovery identity checkpoint (2026-10-22): key 4 now uses eleven class-specific recovery treatments and matching audio families. Five defensive/caster kits establish nonstacking wards on an accepted heal, exposed in the spellbook and existing barrier HUD. Mage recovery/ward uses frost blue separately from offensive fire. Next acceptance: live healing/defense balance, listening and readability during movement; party support, summons, transformations and broader rotations remain open. See docs/class-combat-effects.md and manual check 205.

Frontier expansion checkpoint (2026-10-22): the island spans 58 × 62 m, with new western/coastal/northern routes, three named quest residents and three additional assignments (twelve total). Two battles use the expanded regions; a three-stone coastal survey introduces exploration progress. Atlas, minimap, waypoints, ground sampling, collision and navigation use the new bounds. Save version 13 retains survey notes and migrates versions 1–12; level 10/five talent points remain capped. See [frontier expansion](docs/frontier-expansion.md) and manual checks 202–204.

Next world acceptance: live travel/camera checks at the new boundaries, melee/ranged encounter balance, survey and dialogue readability, and scenery density in the open southern meadow. Terrain elevation, bespoke NPC/enemy art, ambient schedules and independent regional spawns remain open. Current test evidence is in progress.md.

Class effects checkpoint (2026-10-22): eleven kits now have different contact shapes and school palettes; ranged releases distinguish physical bolts/muzzle flashes, holy lances, nature lightning, fire comets, soul strands, psionic lenses and musical wavefronts. Cast preparation follows the solved hand/weapon and cancels with the action. Live barriers, roots, snares, stuns and exposure follow actual simulation state. Empowered contacts carry a second visual layer; class release sounds and absorption audio use the existing bounded mixer. Bright shader cores retain school hue. See [class combat effects](docs/class-combat-effects.md) and manual checks 199–201.

Next acceptance: sustained combat and audio/readability review across camera angles, busy scenes and all eleven classes. Broader rotations, summons/forms, reload/instrument mechanics, production VFX artwork and character silhouettes remain open; this pass improves presentation of the existing mechanics.

Class effects validation: all 36 Ninja Debug/Release suites pass, including 75 new native captures, event/timing/lifecycle checks and shader hue probes. Fixed effect state remains below 16 KiB, the frame cap stays at 6,144 vertices, and complete PCM remains below 2 MiB. Current runnable outputs are the Ninja game and launcher; see progress.md for logs and the existing Visual Studio tool-session build limitation.

Class combat checkpoint (2026-10-22): all eleven kits now have class-specific attack clocks and named reserves with different empowered heavy effects. Melee classes retain target-seeking charges; ranged classes use continuous backward escapes with collision, threat-facing poses and class-colored wakes. Six ranged kits require stationary heavy preparation, while basics and Druid/Bard heavies remain mobile. The combat HUD, target effect timers, barrier feedback, class inspector and N spellbook expose these rules. Save version 12 remains compatible; reserves/effects are transient. See [class combat disciplines](docs/class-combat.md).

Next class work: sustained balance playthroughs across all eleven kits; additional rotations, pets/forms, weapon reload/instrument mechanics, class clothing silhouettes and richer locomotion. The current reserve model shares a basic-to-heavy structure with distinct outcomes; it does not yet reproduce full MMO class systems. Production character art and subjective feel/readability acceptance remain open. Manual checks 196–198 cover this pass.

Validation: all 35 Ninja Debug and Release suites pass, with eleven new HUD captures and no Release compiler warnings. The Visual Studio solution build is blocked in this session by cmd.exe/MSB6003; use the current Ninja outputs for this pass. See progress.md for logs and limitations.

Rendering performance checkpoint (2026-10-22): replaced per-vertex cloud-volume integration with a shared 64-square lighting field, retaining two-metre sample spacing and exact evaluation outside its bounds. Phase changes refresh before visible world draws; unchanged phases, portraits and culled geometry avoid unnecessary updates. Startup resource binding and render-target/SRV transitions are explicit. Cost is 16 KiB of texture storage plus a 16-byte constant buffer; geometry, sky detail, shadow filtering, UI and gameplay are retained.

Three paired Release runs measured 30.8–44.6% lower median frame time across stationary, walking, combat and merchant/portrait workloads. Walking p95 is slightly worse (+0.034 ms), and combat p95 is essentially unchanged: remaining performance work includes sky-heavy views and visible, longer-session frame pacing. All 34 Ninja Debug and Release suites pass. Full-cycle and field-boundary lighting comparisons stay within 1 RGB level. See [measurements and limits](docs/graphics.md#shared-cloud-lighting-2026-10-22) and manual check 195; hidden benchmarks are not an interactive FPS guarantee.

Character creation/save repair checkpoint (2026-10-22): fixed shortcut letters in names, Caps Lock/Shift handling and preview-name resets at word boundaries. Creation can retry after a transient folder error without losing the draft. Shared bounded profile I/O now compares against the last accepted snapshot and serializes updated writers, preventing a stale F5 from replacing newer progress. Unique owned temporary files replace the reused .tmp path. Melee range retains its 2.5 m precision in the class inspector. No new save format or visual assets.

Character creation checkpoint (2026-10-22): the hall now separates the saved roster, class inspector and appearance/name editor. An explicit Create character button opens all eleven classes with real starting abilities, roles and N-key talent paths. The editor previews five skin tones, hair colors and tunic palettes on the live model; explicit confirmation saves a new profile and returns to the roster before world entry. Cancellation, occupied slots and save failures are handled without replacement. Save version 12 migrates older appearances and preserves cosmetics across world/C views, reload and restart.

The current roster retains one hero per class. New body types, facial shape/hair geometry editing, multiple heroes of the same class and profile deletion/renaming remain future work. Production character artwork remains a separate milestone. See [creation controls](docs/classes-and-campaign.md) and manual checks 189–191.

Antique interface artwork checkpoint (2026-10-22): replaced the procedural green chrome with original bronze acanthus relief, worn leather, burgundy primary buttons and a 25-cell painted equipment/spell atlas. Launcher and character selection share an illustrated chapter hall; roster/equipment figures remain live 3D models. The shared frame also covers game menus, build, quests, trade and map borders. Nine-slice geometry, mipmapped textures and smooth GPU-interpolated gradients preserve detail across sizes. See [actual application captures](docs/ui-art-review.md) and [asset provenance/prompts](assets/ui/README.md).

The complete Debug/Release suites pass; native UI checks cover launcher scaling and roster/panel input. This completes the material-art replacement for the current UI surfaces. Remaining visual work: production champion anatomy/materials and class clothing, richer world assets, additional class-specific spell motifs and subjective play/DPI acceptance. The illustrated hall is not a playable level. Save formats, hit regions and combat rules are unchanged by this visual pass.

Class equipment checkpoint (2026-10-22): all eleven classes now have matching weapon identities in the world, roster, character panel, bag, rewards and trade. Ten cached original weapon meshes accompany the existing Warrior blade: mace, hand crossbow, scepter, three staffs, focus, baton, pistol and cleaver. Physical launchers have a continuous aim channel, muzzle-based straight traces and distinct release sounds; spellcasters retain palm/shield casting. Fixed grip sockets, melee trail lengths and ground clearance follow the visible form. Existing item tiers/stats, prices, class saves and progression remain compatible.

All 34 Debug/Release suites and five focused Visual Studio checks pass; 46 new equipment captures supplement the existing action views. See the latest `progress.md` entry for costs, evidence and live-test limits.

Next character work: class clothing silhouettes and richer anatomy/hair; skeletal/animation import; authored materials; additional ability/reload/instrument mechanics; terrain-aware foot placement. This equipment pass advances class readability, but does not complete production character art or the full reference game's animation library. See `docs/classes-and-campaign.md`, `docs/graphics.md` and manual checks 183–185.

Class action checkpoint (2026-10-21): original code-authored class motifs now shape basic/heavy actions and restoration, before the existing limb solves. Quick ranged attacks use compact gestures; heavy casts have preparation, release and follow-through. Cancellation settles over 160 ms, free wrists avoid the old rotation seam, spell traces launch from the solved palm/shield face and airborne traces arrive on grounded targets. Warrior retains its established blade/Mend motion; Paladin and Demonologist add weight to that base. This is a first per-class action library; distinct weapon/clothing assets and weapon-specific mechanics remain the next character milestone. See manual checks 181–182.

Class/campaign expansion (2026-10-21): eleven playable class profiles now have local character creation, one save slot per class, four named actions and three distinct N-key talent disciplines with class-specific upgrade values. The original two quests lead into seven further dispatches with ranked reaver/veil-hunter/captain squads and a level-ten cap; five talent points arrive at levels 2/3/5/7/9. Version 11 profiles migrate earlier saves. Ranged casting adds a timed gesture, class-colored trace and dedicated launch sound. The launcher, roster, build screens and shared panels use aged metal decoration; the atlas has worn paper edges, folds and stains. See `docs/classes-and-campaign.md` and manual checks 177–180.

Next class/character work: distinct weapon and clothing silhouettes, expanded per-class clips tied to real class weapons, broader quest objectives and encounter locations, and measured playthrough balance across all eleven kits. Pets, transformations, firearms, instruments and full class resources are not implemented. The connected body/hand meshes, eleven locomotion clips, blend controller and foot/hand/balance corrections remain in place; production anatomy, imported skeletal clips and sloped-terrain support are still open. The historical checkpoints below describe earlier milestones and their then-current scope.

Character-selection checkpoint (2026-10-21): every normal launch now opens a native in-game selection screen showing the current hero's nickname, derived level, class and equipped idle preview. Enter World restores the validated saved campaign; a missing save offers the starter, while invalid saves block entry. Selection freezes gameplay, supports keyboard/mouse/rotation/F11, and rejects stale save/gesture transitions. This uses the existing single campaign character and unchanged save format. Character creation, editable names, multiple slots and additional playable classes remain future work. See manual check 176.

Native launcher checkpoint (2026-10-21): `MediterraneanLauncher.exe` now starts the sibling game with fullscreen/windowed mode, fitted window-size presets and optional saved-progress loading. It remembers local choices, reports running/exit/missing-build states, rejects repeated launches and provides guide/save-folder actions. The branded native interface embeds our own village capture and supports scaled layouts and keyboard navigation. All 30 Debug/Release suites pass; live launcher acceptance is manual checks 174–175. See `docs/launcher.md`. Account services, signed patching/installers and a distributable save/content layout remain separate future work; the existing game/asset priorities below remain open.

Static asset pipeline checkpoint (2026-10-21): a bounded offline OBJ compiler now embeds an editable, original blade mesh through CMake. The blade has bevels and a recessed centre groove while preserving grip/effect anchors and existing materials. Invalid exports fail with line diagnostics and retain the previous generated header. Parser, compiler and GPU integration checks bring the suite count to 28; Debug/Release pass. See `docs/asset-authoring.md` and manual check 173. This completes the first static equipment import slice; skeletal/animation import and final character art remain open.

Hand surface repair checkpoint (2026-10-21): fixed palm/handle intersection and inconsistent triangle winding in the continuous hand meshes. Winding now follows the sampled volume; surface normals follow the actual mesh. Directed-edge/outward-volume and triangle-interior grip regressions pass for every detail level, along with all 26 Debug/Release suites and Visual Studio startup/combat/veteran checks. Manual check 172 covers live inspection. Current anatomy, arbitrary-item fitting and the remaining priorities below are still separate work.

Continuous-hand checkpoint (2026-10-21): palms and all five fingers now form a welded, weighted surface driven by sixteen rigid bones. Bare/gloved world hands and portraits retain the existing grip/cast poses, solved wrist anchors and weapon paths. Three hand detail levels follow their owner; both shadow passes use the same deformation. A localized receiver correction removes triangular finger-shadow marks while retaining external occlusion.

All 26 suites pass in final Debug/Release, twelve shader entries match independent compilation, and Visual Studio spawn/combat/veteran checks pass. Shader compilation now runs during the CMake build, with embedded bytecode and build-time failures: two hidden checks reach their first captured frame in 0.49–0.50 s instead of 8.4–15.2 s with runtime compilation. The visual change adds 1.08 MiB of shared mesh data and a 64 KiB hand palette; short workload CPU medians increase 1–8%. See `docs/graphics.md` for the full tradeoff and manual checks 170–171 for live acceptance. This completes procedural continuous hand skinning and hand LOD; artist-authored anatomy/topology remains open.

Head/equipment distance-detail checkpoint (2026-10-21): character attachments now follow the body's projected-size decision and hysteresis after the final camera is set. Heads have medium/far surfaces; hair, boots and rounded equipment use lighter shared meshes; tiny facial/armor fittings disappear only at their assigned distance level. Nearby characters and portraits retain full detail. Color and both shadow passes use the same selected geometry, and scenery stays independent. F3 reports simplified/omitted parts.

All 25 suites pass in Debug/Release, with focused Debug checks after the final queue-copy optimization, and Visual Studio spawn/combat/veteran runtime checks pass. Eighteen rendered comparisons retain the tested silhouettes within two pixels; near views and portrait pixels match full detail exactly. The paired benchmark submits 3.2–10.4% fewer triangles at a cost of 126 KiB of immutable geometry and additional batches. Gameplay CPU medians improve slightly, while portrait/tail results remain mixed. See `docs/graphics.md`; live transitions and long-session acceptance are manual checks 168–169.

Current remaining priorities: extend the static OBJ workflow to skeletal/animation assets and authored materials; artist-authored anatomy/clothing/hair; richer hand anatomy and arbitrary-item fitting; crowd and portrait profiling; original painted interface artwork; terrain-aware movement and additional class abilities. Body, head/equipment and hand LOD are implemented for the current procedural character set. Historical checkpoints below describe their own revision; their later milestones are superseded by newer entries above.

Hand and grip checkpoint (2026-10-21): shaped palms, five articulated fingers, opposed thumbs and fixed-length phalanges replace the rigid hand ridges. Free hands relax/open with the existing Mend envelope; swords and shields retain a grip. A common weapon frame fixes guard misalignment and forward-axis flips while preserving blade centreline/effect points. The same construction runs for world actors, gloves and portraits.

All 24 Debug/Release suites pass, followed by focused hand checks after the final thumb correction; Visual Studio spawn/combat/veteran checks pass. Twelve hand views cover equipment, attacks, casting, flight and portraits. Geometry adds 13.6 KiB, while lighter shared phalanges reduce submitted triangles by 1.7–2.3%; CPU frame medians remain within 1% in the short paired benchmark. See `docs/graphics.md` and manual checks 166–167. Next character milestones remain continuous authored hand skinning, better anatomy/clothing/hair and an import/authoring workflow; head/equipment LOD is implemented in the newer checkpoint above. This pass does not claim final character art.

Face and attention checkpoint (2026-10-21): the character now has a denser continuous nose/cheek/chin surface, shaped lips, recessed eye rims with irises/pupils, and inner-ear detail. A bounded controller adds asynchronous blinking, focus/hurt/welcome expressions and smooth head/eye attention toward selected opponents or nearby NPC interactions. Hair, ears and helmets follow the neck transform while hands, weapons and combat directions remain unchanged. Portraits blink independently. Curved-face shadow sampling removes triangular self-shadow marks and still receives external occlusion.

All 23 Debug/Release suites, ten shader entries and Visual Studio spawn/combat/veteran runtime checks pass. FaceTests covers five update rates, target loss/rear seam, lifecycle, neck/weapon invariants, actual eye-only pixel changes, occlusion and twelve render views. Manual checks 163–165 cover moving/equipped views and live acceptance. This is an initial procedural facial presentation system; authored likenesses, a deformable facial rig, jaw/teeth/tongue, speech synchronization, richer hands and an import/authoring workflow remain open. Geometry and performance costs are recorded in `docs/graphics.md`.

Character detail/performance checkpoint (2026-10-21): three cached body meshes now follow projected screen size, with per-actor hysteresis, full-detail portraits and matching color/shadow geometry. Medium/far bodies use 52%/76% fewer triangles; close-up captures remain pixel-identical. Bind transforms are cached and rig normal transforms avoid per-frame general inverses. F3 and benchmark reports expose near/mid/far body counts.

All 22 Debug/Release suites and Visual Studio spawn/combat/veteran runtime checks pass. Two paired Release runs show 5.0–7.0% lower gameplay CPU medians and 5.6–12.0% fewer peak submitted triangles; the portrait workload is effectively unchanged. The tradeoff is 626 KiB of additional immutable mesh storage and extra mesh batches. See `docs/graphics.md` for measurements and limits; manual checks 161–162 cover live transitions and sustained play. Next character work remains authored anatomy/topology, hands/faces and an import/authoring workflow; equipment LOD, larger crowds and portrait-tail profiling are separate extensions.

Character bug checkpoint (2026-10-21): repeat jumps now release the visible landing crouch instead of snapping upright; the settle clip uses actual contact age and survives takeoff. Skinned limbs use the solved elbow/knee plane to avoid forearm twist flips during attacks. Regressions cover five update rates, repeated/queued jumps and joint-relative skin motion. All 22 Debug/Release suites and Visual Studio spawn/combat/veteran runtime checks pass; manual checks 159–160 cover live acceptance. This repairs the continuous-body milestone; detailed character art, terrain-aware physics and the existing portrait performance follow-up remain open. Body LOD is implemented in the newer checkpoint above.

Character body/controller checkpoint (2026-10-21): replaced rigid torso/limb assemblies with a connected 18,732-triangle weighted body, ten-bone GPU skinning and matching color/shadow/portrait deformation. Eleven code-authored locomotion clips now blend forward/back/side travel, turns, starts/stops and flight/landing, before the existing contact and hand solves. All 22 Debug/Release suites, ten shader entries and Visual Studio spawn/combat/veteran runtime checks pass. Manual checks 157–158 cover appearance and long-session acceptance; `docs/graphics.md` records geometry and performance costs. Next character work is authored anatomy/topology, richer hands/faces and an import/authoring workflow; distance LOD is implemented in the newer checkpoint above. This implements the first continuous-body/clip/controller integration; it does not claim production character art or terrain-aware physics.

Animation bug checkpoint (2026-10-21): reproduced and fixed frame-delayed player/enemy recoil, enemy hit tint that outlasted its contact time, and weapon snaps when timed attacks entered or left an airborne/landing/burst layer. Reactions now preserve each contact timestamp, including multiple hits in one frame. All 21 Debug/Release suites and Visual Studio spawn/combat/veteran runtime checks pass; manual check 156 covers live appearance. The continuous character mesh, authored clip library and broader animation-controller milestone was outstanding here; its first integration is recorded in the newer checkpoint above.

Combat timing checkpoint (2026-10-20): fixed frame-end enemy effect timestamps, lost post-impact recovery time and fatal hits resolved by actor-vector order. Contacts now resolve chronologically, with elapsed time retained across player/enemy frame splits. Regression coverage includes misses, multiple hits, defeat and player/enemy ties at five update rates. All 21 Debug/Release suites and Visual Studio spawn/combat/veteran runtime checks pass; live feel remains manual check 155.

Performance checkpoint (2026-10-20): static scenery preparation is cached and sky ray marching skips pixels hidden by opaque geometry. Paired Release runs show 6.1–9.6% lower median CPU frame time, up to 24.3% lower p95, with identical draw/triangle counts and 92 pixel-identical captures. All 21 Debug/Release suites and Visual Studio runtime checks pass. See `docs/graphics.md` for methodology, CPU/GPU results and the 225 KiB cache tradeoff. Manual check 154 remains for live fullscreen/long-session acceptance; future editable maps must invalidate the cache.

Input stability checkpoint (2026-10-20): fixed lost native cancellation notifications outside RMB capture, stale build confirmations/inventory drags, and input transitions/scroll surviving an interruption. A failing hidden-window regression now passes, with all 21 Debug/Release suites and Visual Studio spawn/veteran runtime checks green. Manual check 153 covers physical focus/window transitions. This closes a lifecycle gap in the loadout milestone without changing progression, combat balance or the save format.

Saved-build checkpoint (2026-10-20): implemented three persistent slots, six specialization presets, current-equipment stat comparison and separate apply/store/overwrite confirmations in N > Saved builds. Applying preserves cooldowns and cannot heal; storing changes only the chosen slot. Version 10 migrates old saves with their active choices intact and validates every saved allocation. All 21 Debug/Release suites and the Visual Studio spawn/veteran runtime checks pass; manual checks 150–152 remain. Next build milestones: additional active abilities with real animation/contact/effect integration, progression beyond the current level-three map, then broader build-balance playtests. Named/exportable builds and equipment loadouts remain future extensions.

Champion build/spellbook checkpoint (2026-10-20): nine talents now offer two alternate specializations per branch. Executioner changes Heavy damage at contact, Pursuit shortens future Dash cooldowns, and Mercy adds conditional emergency Mend healing. N includes an inspectable four-spell book with current values and linked upgrades, plus confirmed free out-of-combat talent resets that preserve cooldowns and cannot heal. Version 9 migrated old saves and preserved existing choices; the version-10 loadout checkpoint above supersedes its save format. All twenty Debug/Release suites and Visual Studio spawn/veteran runtime checks passed for that checkpoint. Manual checks 147–149 remain for play balance and physical input.

Motion stability checkpoint (2026-10-20): fixed jump-release snaps in pelvis, feet, arms and boot headings, plus a periodic cloak-clock discontinuity. A 2,808-case takeoff sweep at 30/60/144 Hz and the ten-second cloak regression pass; all twenty suites pass in Debug/Release, and the rebuilt Visual Studio executable passes hidden spawn/veteran runtime checks. Confirm the subjective result with manual check 146 before further motion tuning. See progress.md for measured reproduction and validation.

Motion/equipment follow-up (2026-10-20): implemented contact-driven weight transfer, torso banking, a departing-stride blend for running jumps, a continuous folded cloak with damped movement and matching shadows, and richer equipment/inventory presentation. The cloak replaces the rigid segmented panels; authored/skinned bodies, cloth self-collision and painted UI artwork are still future milestones. Validate the subjective result with manual checks 143–145; see progress.md for build and runtime evidence.

Recorded-reference implementation checkpoint (2026-10-20): completed the first integrated motion/combat/HUD pass from allods_fight_interface. Melee contact is timed, the player and enemies use coiled torso/weapon strokes, directional locomotion has more deliberate acceleration and stride speeds, and jump takeoff unfolds before the air tuck. The HUD has combat-side unit frames, an action clock, illustrated ability slots, radial cooldowns and parchment dialogue. Twenty Debug/Release suites pass; see progress.md for runtime evidence.

Next visual milestones remain authored continuous character surfaces, an original painted icon/frame atlas, richer terrain composition, additional real class abilities and a dedicated leap/slam ability. The recording's roughly one-second leap is an ability reference, not a measurement of ordinary jump gravity. Current collision remains a flat-map swept character controller; slopes, moving platforms and rigid-body interactions are still future work. Validate manual checks 139–145 before tuning these constants again.

Current validation checkpoint (2026-10-19): the merged game builds in Visual Studio Debug and Ninja Debug/Release. All nineteen native suites pass. The generated quest-header compilation/linker errors and detail/far shadow transition regression are fixed; four Visual Studio startup/save scenarios produce 144 captures. Historical unavailable-toolchain notes below describe earlier attempts. Next acceptance is interactive checks 134–138 and long-session play; see progress.md for evidence and limits.

Left-side quest dialogue is implemented for both campaign quests: paginated authored story, objectives, reward previews, explicit acceptance/completion and delivery receipts. Quest text has a dedicated directory and is embedded during the build; journal and dialogue share metadata. QuestTextTests, QuestDialogueTests and progression/simulation/interface suites pass in Debug/Release; all 36 scaled dialogue captures are generated, with representative offer/reward views inspected. Manual checks 134–135 remain pending. Branching conversations, localization and additional quest chains remain future work.

Spell 3 now approaches the selected enemy: 5 m acquisition range, 1.5 m melee stand-off, up to 3.5 m actual travel and a 0.34-second burst. It follows the accepted actor independently of later selection changes, faces that actor and rejects unavailable targets without cooldown or movement loss. TargetDashTests and the related native suites pass; effect diagnostics are generated. Subjective visual/control acceptance remains manual check 133. This supersedes earlier forward-dash behavior described below.

The follow-up dash pass adds launch compression, alternating push/catch legs and a short post-stop brace. A fixed-time sampled wake now has tapered bright cores, raised side ribbons, moving pressure arcs and a grounded finish ring. Normal-stop effect/recovery timing retains its position inside the simulation update. Range, travel duration and cooldown remain unchanged. Native motion/animation/effects/foot-placement/audio suites pass in Debug/Release; manual checks 131–132 and live performance acceptance remain pending.

Startup recovery checkpoint (2026-10-19): the MSVC shader-literal build failure and resulting mixed-library startup crash are fixed. The reproduced `0x43340008` crash no longer occurs in hidden startup/render checks. The subsequent merged-game repair also resolves the outstanding detail/far shadow transition check (22 levels maximum step across four directions; required below 25). The remaining startup acceptance is interactive check 136; see progress.md for evidence.

Spell 3 now has a stronger physical burst and dedicated effects in source: an early acceleration peak, longer braking, drive/bracing/recoil poses, an actual-path cyan wake and launch/stop/contact pulses. Range remains 3.5 m, cooldown five seconds; duration is 0.34 seconds and other abilities wait for the dash to finish. Next acceptance is native Debug/Release motion, combat, effects, animation, foot-placement and audio regressions; six dash captures; live checks 128–130. The Visual Studio locator/toolchain is still unavailable, so the changed motion and visual result have not been run. Uneven terrain, dynamic rigid bodies and authored animation remain future work.

Champion build progression is implemented in source: N opens a connected talent menu with Arms, Guard and Spirit branches; levels 2 and 3 each grant one point, and six upgrades change real champion stats. Save version 8 preserves choices and migrates versions 1–7 with earned points available. Next acceptance: build Debug/Release, run TalentTests and the expanded progression/trade/interface suites, inspect champion-build captures at small/fullscreen/ultrawide sizes, then perform manual checks 125–127. The native build remains blocked by the missing Visual Studio locator/toolchain. The current map supports levels 1–3; a larger level range, additional class abilities, more branches and respecialization remain future work.

The sky refinement now uses a shallow ray-marched cloud volume with billows, internal shading, softer edges, a compact sun glow and a cooler horizon. Broad cloud shadows use interpolated vertex lighting; the 384-byte scene constants and GPU texture allocations are unchanged. Eight-entry compilation and isolated WARP opacity/drift/light-agreement diagnostics pass. Next acceptance is native Debug/Release suites, whole-world/portrait/combat inspection and target-resolution CPU/GPU measurements, especially sky march and vertex cost (manual checks 123–124). The native build is still blocked by the missing Visual Studio locator/toolchain. Flying through clouds, temporal reconstruction, full multiple scattering, weather/day-night systems and authored sky art remain future work.


Four additional starting wearables and ten equipment slots are implemented in source, with visible shoulder guards, gloves, a pouch belt and a short cloak. Save version 7 migrates versions 1–6; new gear participates in real inventory and two-row buyback. RMB now turns the champion while stationary and keeps camera-facing body direction while strafing/backing. Next acceptance: build Debug/Release, run the expanded inventory/trade/interface/motion suites and existing regressions, inspect equipment diagnostics, then perform manual checks 121–122. The native toolchain remains unavailable; appearance, motion feel and submission cost are unverified.


The atlas and minimap now have a hand-drawn parchment treatment in source, with ink coast hatching, illustrated landmarks, muted washes and atlas marginalia. The existing world/waypoint mapping and texture allocation are retained. Build and inspect the new scaled atlas diagnostics, then perform manual check 120 once the native toolchain is available; artistic acceptance remains pending.

RMB camera cursor capture is implemented in source: hide and pin at the press position, rotate using foreground raw motion, restore on release, and cancel safely across focus/menu/display/lifecycle changes. Inventory right-click behavior remains available. Next acceptance is to build Debug/Release, run the expanded InterfaceTests and the existing regression suites, then perform manual check 119. Validation is currently blocked by the unavailable Visual Studio compiler/locator and Windows SDK headers; prior passing results do not validate this source change.

Motion continuity pass: spring-based body lean/travel/jump-phase channels, eased landing compression and an event-driven Mend casting gesture are implemented. Manual check 118 covers subjective feel and combined actions; this remains procedural animation, with authored locomotion/cast clips still a future art task.

Village facade geometry now includes stone courses, corner masonry, window and door hardware and chimney detail. Further environment work should address composition/terrain and instance submission cost; current measurements are in docs/graphics.md.

Character detail: denser shared meshes, face contour rings, layered armor/fasteners, knee guards and hand detail are implemented; frame corners and banner trim gain additional relief drawing. Geometry/storage and measured rendering cost are tracked in docs/graphics.md. Natural anatomy, authored surfaces and richer world silhouettes remain the next art priorities.

Character and inventory usability pass: live vitality/XP meters, aligned combat stats, equipment count, free bag capacity and a dedicated item inspection card are implemented. Manual check 114 covers readability and item workflows.

The interface refinement reduces Escape's footprint and improves contrast, material separation and item detail. See `docs/visual-target.md` for the screenshot comparison and remaining gaps: authored icon/frame artwork, character anatomy/equipment, denser character/bag layout and richer world composition. This pass does not claim Allods-quality art.

The initial skill-3 pass introduced a timed, animated dash instead of instantaneous displacement: 3.5 m over 0.28 s with swept collision, eased travel, a dedicated pose, and cancellation/reset handling. Manual check 111 covers visible movement, wall contact, cooldown and evasive timing.

Audio now has active-voice gain budgeting, quieter movement cues, repeat variation and non-musical weapon resonances. Manual check 110 covers volume balance, dense combat and repeated actions. Spatial audio, surface-specific steps, richer ambience and authored recordings remain substantial sound-design gaps.

Locomotion coherence pass: heading follows actual travel through reversals/wall sliding, player body lean responds to acceleration/braking, and jump-camera height tracking is reduced. These address motion presentation and control coherence; terrain remains flat, obstacles remain horizontally swept colliders, and there is no rigid-body or stair/slope solver. Manual check 109 covers live movement feel.

Fixed ground-only interactions at buffered rebound boundaries: shopping, sparring and anchor stabilization now reject upward takeoff even when height is exactly zero. Shared grounded-state checks keep movement presentation and audio consistent. Manual check 108 covers interaction acceptance after an ordinary landing.

Jump responsiveness now includes a 120 ms pre-landing input buffer, exact-contact relaunch and momentum retention across the rebound. Focus/menu/death/load cancellation prevents delayed unwanted jumps. Manual check 107 covers chained jumps and input feel; slopes/stairs remain future physics work.

Movement-weight pass: quicker ballistic jump, directional standing-launch push, takeoff-bound air steering speed, stronger leg tuck/landing compression, and suppressed jump input while movement is captured. Rate/collision tests cover 22–144 Hz and animation tests include uneven steps. Manual check 106 covers actual feel. Sloped terrain and stair traversal remain future work; jump input buffering is implemented in the following pass.

The worn-surface pass adds irregular stone paving, moss/cavity shading in joints, mineral/pit detail in rock, subtle cloth folds and brushed metal. Existing resource limits remain enforced. Character anatomy, hands, authored clothing silhouettes, richer architecture and terrain silhouettes remain the larger gaps to the Allods reference; surface shaders alone cannot close them. Manual check 105 covers this pass.

Sound effects now use layered blade sweeps, impact bodies, healing chimes/reflections, potion bubbles and textured movement cues. Resident PCM remains below 2 MiB with twelve reusable effect voices. Manual check 104 covers listening and overlap; spatial audio, surface-dependent footsteps and authored recordings remain future work.

The follow-up bug pass stops residual approach momentum when anchor stabilization is accepted and corrects the merchant bag potion hint to match supported item use. Manual check 103 covers both cases.

Combat HUD now shows target health/windup timing, visual cooldown recovery, potion stock and richer ability cards. The objective tracker has a contrast backing. Three scaled diagnostics verify disabled-action routing and read-only rendering; manual check 102 covers live combat readability.

Combat feedback now adds directional, slowing sparks, fading color, slash-edge fragments and delayed heavy/interrupt pulses with reduced central glare. Existing fixed effect budgets remain enforced. Manual check 101 covers timing and combat readability; richer authored animation and spatial audio remain future work.

Building materials now include plaster weathering, individual roof-tile variation and subtler warped timber grain within the existing resource budget. Manual check 100 covers live visual acceptance. Better character anatomy, authored props and richer terrain silhouettes remain larger art milestones.

The momentum regression pass fixes stored velocity across focus suspension and one-frame-late mouse menu capture. Automated checks cover focus return, idempotent suspension and opening/closing rendered menus while W is held; manual check 99 covers live Alt-Tab/minimization.

The jump-physics follow-up now applies airborne control on takeoff and splits horizontal motion at actual floor contact. Walking gait/audio count only grounded travel. Analytic regression cases cover 22/30/60/144 Hz; manual check 98 covers feel. Uneven terrain, climbable surfaces and dynamic rigid bodies remain future work.

Last updated: 2026-10-21

## Direction

Build a classic third-person RPG for Windows PC using C++ and a custom DirectX 11 engine. Allods Online is the primary reference for setting, visual direction, and mechanics. World of Warcraft and The Lord of the Rings are secondary references and should not override that direction. Do not use an existing game engine.

Build single-player first and concentrate on one well-developed test map. Keep simulation, world data, and command handling independent of rendering/input so a future MMO server can reuse domain code; networking is not part of the current milestone.

### First playable slice: floating-island outpost

The following are project design decisions, not claims that these systems have been implemented:

- Setting: a small inhabited island surrounded by an astral-like sky, with an outpost, a path, and an enemy camp.
- Visual target: stylized proportions, readable silhouettes, warm timber and stone buildings, believable timber, stone and cloth surfaces, and cool atmospheric distance. Use compact procedural geometry/materials while external art datasets are excluded.
- Controls: third-person follow/orbit camera, WASD movement, mouse camera control, and zoom.
- Combat target: explicit enemy selection, a numbered action bar, cooldowns, range checks, and readable health and target feedback. Start with one melee archetype and one enemy type; existing JS abilities are migration references rather than the final class design.
- First objective: leave the outpost, defeat a nearby enemy, return, and receive a reward.
- Later scope: broader class progression, faction contrast, and astral travel. Multiplayer and ship systems are outside the first slice.

Official reference sources: [Allods setting and factions](https://allods.ru/splash.php?v=7), [class descriptions](https://allods.ru/classes.php), and [game FAQ](https://allods.my.games/en/game/faq). These support the fragmented-world setting, faction identity, class roles, and astral travel references. Exact combat timing and visual specifications still need focused reference review; do not invent engine internals or treat current live-game balancing as a classic-era specification.

This is a proposed implementation sequence, not a list of completed features. See [progress.md](progress.md) for verified status.

## Implementation checkpoint - 2026-10-18

Debug and Release builds pass using Ninja/MSVC with fourteen regression suites and 132 hidden render captures per configuration, including interface layouts, outfit changes, sparring, the shop, buyback, eight close-up poses and seven environment views. Gameplay starts fullscreen; Escape opens a live menu. The supplied Allods screenshot guides the green/gold frames, independent character/bag windows and circular minimap. The bag has 24 real cells, drag swaps, stack splitting/merging, sorting, comparisons and six worn slots; see [interface design](docs/interface.md). The village quartermaster sells bounded supplies, a helm and shield, accepts bag items and retains them in persistent buyback. Purchased gear changes both character views and combat protection. Character presentation now uses shaped heads/boots, fitted hair, fixed-length limb poses and hand-attached equipment. A four-workload Release benchmark covers walking/orbit, combat and the merchant alongside the stationary HUD; see [graphics budgets](docs/graphics.md). The map contains a two-quest campaign, levels 1–3, a captain, anchor stabilization, rewards, progress-preserving death recovery and repeatable nonlethal practice without reward farming. Version 6 preserves exact split stacks, worn gear, purchases, buyback and balanced gold while migrating versions 1–5. Interactive input, combat feel and final art acceptance still need playtesting.

### Next work on this map

The prototype now has original synthesized ambient music and gameplay effects through XAudio2, with session Music/Effects controls, focus suspension and bounded voice/data budgets. Fifteen suites include silent synthesis/event/device checks. Movement audio now tracks accepted actions, including dash reuse on the cooldown-expiry frame and audio-history resets. Audition the generated previews and manual checks 93–96 before tuning the mix; authored recordings, spatial audio, adaptive battle music and automatic device recovery remain future milestones.

The client now has an emerald/gold native cursor with DPI-scaled antialiasing and a tip-aligned hotspot. It changes no desktop cursor settings. Automated checks cover four DPI sizes; manual check 92 covers real window transitions, click alignment and mixed-DPI monitors.

Equipment comparison hover cards now expose actual stats/deltas, quantity, value and contextual actions without selecting each item. Shop Buy buttons show pre-purchase comparisons. Six scaled render diagnostics supplement summary and pointer regressions. Manual check 91 covers tooltip readability and overlay behavior; further interface polish should follow live findings.

Character collision now uses swept circles with tangent sliding for walking, enemies and dashes, removing the old X-before-Z response. Tests cover wall contact, thin obstacles, rounded corners, island boundaries and rate agreement. Manual check 90 covers physical feel; uneven terrain, step climbing and dynamic rigid bodies remain separate future milestones.

The blade-trail follow-up fixes high-update-rate history truncation with time-spaced samples and a live tip. The fixed 32-sample pool now covers the intended 160 ms duration at high rates. Rendered 60/144/1000-Hz regressions supplement existing lifecycle checks. Manual check 89 covers live high-refresh motion; reference footage is still needed for artistic timing acceptance.

Instance preparation now avoids per-object general matrix inverses and redundant square roots. The three-run hidden comparison shows modest CPU gains with unchanged rendering budgets and only isolated one-level pixel rounding differences. Continue profiling actual fullscreen workloads before adding complexity; this optimization assumes the renderer's existing unsheared transforms. See progress/graphics for measurements.

Both shadow layers now use cubic filtering with the existing sixteen comparisons and receiver-plane depth correction. Thin/contact shadows have stronger fixture contrast and smoother filter weights; rasterized moving casters and cascade transitions still need live inspection. Manual check 87 covers nearby feet/fences, camera movement and the sharper near/far transition. Variable penumbrae and authored lighting remain future work.

Camera distance now uses a velocity-preserving critically damped spring for wheel zoom and obstruction recovery. Collision still retracts immediately and clears momentum; the existing 100 ms clearance delay suppresses obstacle-edge pumping. Regression checks cover smooth starts/reversals, 30/60/144-Hz agreement, collision priority and invalid time. Manual check 86 covers live camera feel before further tuning.

Recovery feedback now distinguishes successful Mend with green ascending ribbons from a smaller gold potion pulse. Both expire within 0.8 seconds at their activation position. Full-health/cooldown rejection, healing/save equivalence, expiry, reload and equal-time rendering have automated coverage; manual checks 84–85 cover movement and fullscreen readability. The combined build has fourteen suites, 132 smoke views, 36 effect diagnostics and twelve foot-placement views. Further ability animation and audio remain future work.

The foot-placement milestone adds world-space support contacts for the player and enemies, lifted walking/running/turning steps, stable boot headings, arm counter-swing and pelvis compensation. Fixed 240 Hz contact decisions resolve the initial frame-rate-dependent step ordering. Fourteen suites, 132 smoke views, 28 effect diagnostics and twelve foot-placement views validate the combined build; manual checks 81–83 cover live feel. No new meshes, textures or shaders are required. Next movement work should build on recorded reference footage and interactive findings; sloped terrain, stairs, authored clips and skeletal skinning remain separate milestones.

The combat-effects milestone now includes layered gold/cyan crescents, a delayed violet Heavy Strike counter-sweep, contact halos, expanding rings, tapered sparks and rising motes. This follows the requested expressive Asian-MMO visual direction while retaining fixed pools, one additive depth-tested batch and the existing upload buffer without effect textures. Thirteen suites, 132 smoke views and 28 additional effect diagnostics pass in Debug/Release, including equal-time 30/60/144-Hz rendering, ring occlusion and maximum overlapping effects. Damage, range, cooldowns and save version remain unchanged. Review manual checks 74–80 for attack readability from different camera angles and fullscreen cost before adding sound or new abilities. See [graphics budgets](docs/graphics.md) for measured cost and remaining limits.

The surface/lighting milestone adds packed material relief/roughness, object-aligned triplanar textures, warm/cool linear-light shading, irregular paving and layered clouds. Its bug-fix follow-up anchors the sky to the current camera direction and corrects grazing shadow stripes. It retains existing geometry and fixed asset allocations while increasing pixel-shader work; the measured cost and process-memory change are recorded in [graphics.md](docs/graphics.md). Debug/Release pass twelve suites and 132 captures, including texture anchoring, sky-camera behavior and portrait isolation. Manual checks 70–73 govern visible acceptance. Continue toward authored character/clothing detail, foliage composition and physical atmosphere after assessing this material pass during actual play.

The defeat follow-up cancels stale enemy telegraphs, prevents movement/separation after a fatal hit, and lets enemy strike poses settle while combat is suspended. Older defeated saves cannot restore a frozen pose or warning cone. Combat, animation and immediate-load rendering regressions pass alongside all twelve suites and 132 captures in Debug/Release. Manual check 69 covers live defeat/load/recovery acceptance; see [progress.md](progress.md) for the failing reproductions and final logs.

The CPU performance pass prepares frusta once per view, packs visible instances with a stable counting scatter, and reuses fixed interface curve samples. All 132 Release captures match the prior build byte for byte. Three paired hidden workload runs show about 5% / 12% / 6% lower CPU frame time for walking / combat / merchant; the stationary workload shows no consistent gain. Twelve suites and 132 captures pass per configuration, with unchanged fixed GPU allocations. Continue with visible, paced performance profiling before increasing scene complexity; manual check 68 covers that acceptance step.

The shadow follow-up fixes fully culled queues leaking geometry between world and character preview, plus premature upload overflow after adding the second map. Each distinct visible object is now uploaded once and shared by the shadow/color passes with the same fixed buffer. Regression fixtures reproduce both leak directions and the 1,400-object failure; exact 4,096/4,097 boundary checks retain the hard limit. See [progress.md](progress.md) for validation and manual check 67 for preview transitions during play.

The focused-shadow milestone adds a 20-unit detail projection beside the fixed 62-unit whole-island projection. Both use 1024-square depth layers, adding 4 MiB for 3.1 times finer nearby sampling. Texel snapping and an overlap blend stabilize coverage; separate light culling and a depth-only shader bound the extra work. Thin-post retention, grid stability, blend transitions and distant fallback now have regressions. Twelve suites and 132 captures pass per configuration. Review manual checks 64–66 and the measured cost in [graphics.md](docs/graphics.md); local shadowed lights and sustained interactive profiling remain future work.

The latest smoothness pass adds velocity-preserving player turns and player/enemy gait/attack blends, plus eased foot-lift and air-extension boundaries. Physical stopping and committed enemy facing remain authoritative. Twelve suites and 132 captures pass in Debug/Release, with new start/stop/reversal, boundedness, reset and update-rate checks. Run manual checks 61–63 to tune visible response; flat-ground foot planting is implemented in the newer milestone above; skeletal clips remain planned.

The animation follow-up fixes missed consecutive-hit reactions, enemy flashes/recoil persisting after defeat, and frame-dependent landing compression. Transient damage events replace timer inference; within-step contact timing keeps landings consistent at 30/60/144 Hz and uneven update intervals. These regressions, event/save lifetimes and all twelve suites pass in both configurations with 132 captures each. Review manual checks 59–60 before accepting the temporal feel.

The character-animation milestone now adds separate rise/fall poses, height-aware leg extension before landing, knee compression, idle breathing/sway, movement lean and damage recoil. World NPCs and the equipment portrait share idle presentation, while player/enemy reactions read actual simulation state. Twelve suites and 132 smoke views cover the new layers, including four real jump stages. Review manual checks 56–58. Authored anatomy/clothing, uneven-terrain foot placement, skeletal clips and sound remain future work; this pass reuses all existing meshes and textures.

The earlier shadow refinement retained the original 4 MiB sun map, added explicit caster flags and replaced the large uniform bias with a surface-aware tent filter. It fixed material-dependent missing shadows and weak contact from low objects. `ShadowTests` brought the total to eleven suites at that checkpoint, with GPU pixel checks for contact, slopes, moving/offscreen casters, resize, stale maps and portrait isolation. Review manual checks 53–55 for close trim edges and temporal quality. The focused-map milestone above extends that implementation; further coverage improvements and local shadowed lights remain later work, subject to resource measurements.

The movement pass implements short player/enemy speed ramps, bounded turns, travel-driven gait, strike blending, same-frame waypoint consumption, bounded separation and camera orbit/zoom/height filtering. The newer physics pass replaces instant player stops/reversals with vector momentum, short ground braking and limited airborne control; telegraph facing and damage stay authoritative. MotionTests brings the suite count to ten, including 30/60/144-Hz ramp checks and no-drift/reset/windup tests. Review the feel with manual checks 47–49 before tuning the response constants or moving to authored animation. The newer foot-placement controller adds grounded support; skeletal clips remain planned.

The smoothing follow-up fixes seven reproduced transition issues: frame-dependent jump height and gait, WASD aiming ahead of the visible camera, residual orbit after cancellation, boom oscillation at obstruction edges, stale direct-pursuit targets and close-range stalls behind trunks. Regression failures were captured before the fixes; expanded MotionTests now checks these paths, including continuous-clearance recovery timing and central-panel cancellation. Run manual checks 50–52 for rapid steering, edge-of-obstacle camera movement and close occluded pursuit. Longer paced performance measurements remain separate from visual acceptance.

The environment checkpoint added shared paved/dirt routes, atlas alignment, 131 grass clumps, 18 shrubs, folded leaf crowns and dock clearance fixes. The following landmark pass differentiates the four buildings, adds a covered supply stall and masonry ruin, and replaces the keeper proxy with a dressed NPC. Seven environment views bring the current smoke count to 122. Landmark meshes add about 58 KiB with no extra textures; measured workload costs are recorded in the graphics notes. Interactive visual acceptance remains pending.

The latest bug-fix pass addresses stale panel/load hit regions, UI-to-camera gesture leakage, the starter-sword hotkey while unarmed, and inconsistent quest saves. Automated regressions cover these paths; real desktop input remains the next validation step.

The 2026-10-18 follow-up fixes F11 arriving on the item-drop frame and central panels swallowing defeat recovery. Death now reveals the recovery prompt, and Enter remains usable from reopened panels. These paths have sampled-input regressions; physical display transitions still need the interactive checklist.

The character bug-fix follow-up stops stationary enemies walking in place, turns returning enemies toward their actual travel direction, and clears a player's frozen strike pose on defeat. Navigation and combat regressions cover movement, home arrival, stationary recovery, windup, transient save/load state and fatal counterattacks. Both configurations pass all nine suites and 115 captures; interactive animation acceptance remains on the checklist.

1. Run the expanded fullscreen/interface checklist, including real mouse input, Alt-Tab and DPI/monitor behavior; tune combat/camera/UI from actual findings.
2. Initial terrain, foliage and village/ruin identity passes are implemented. Continue toward authored character/clothing quality, more varied vegetation silhouettes and better motion transitions. The architecture remains exterior-only, the floor flat and the joint solver procedural, with flat-ground planted-foot animation but without skeletal skinning or slope/step adaptation. Keep collision/navigation consistent and retain measured memory budgets. Review the new canopy/gable camera behavior during actual play before adding more large props.
3. Village trading now includes stack splitting, explicit sales and persistent buyback alongside limited supplies, helm/shield and six working slots. Automated tests cover exact-cell use/sale, old-save migration, balanced ownership/gold, denied transactions and repeated sell/reclaim cycles. Run the manual trade/split/reclaim checklist before expanding the item catalog or adding NPC services. Practice still grants no XP/loot and refunds no resources; broader progression remains planned.
4. Use the new walking/orbit, combat and merchant benchmark as a repeatable checkpoint before expanding rendering complexity. Short hidden-workload measurements are recorded in docs/graphics.md; visible interactive performance, larger encounters and long sessions still need measurement. Audio, skeletal animation and class specialization remain later work.

Gameplay tuning and campaign rules are documented in [docs/gameplay.md](docs/gameplay.md). Broader MMO systems and extra maps remain outside this milestone.

## 1. Establish the native development baseline

- Preserve the JavaScript prototype in Git history: `codex/archive-js-prototype` archives the former checkout, and `origin/dev` retains the later JS reference. The active tree is native-only.
- Bring the native source into the active project while preserving local instructions and the JS reference. Source-only import from `origin/C++` was chosen to avoid merging unrelated histories and generated binaries.
- Remove generated build outputs from version control and ignore local build directories.
- Verify the MSVC, Windows SDK, and CMake toolchain without changing system settings or downloading files without permission.
- Build and run the native executable from a clean build directory.
- Document reproducible build, launch, and debugging steps.

Acceptance: a fresh native build opens and closes its window successfully on the development machine.

## 2. Make the engine foundation reliable

- Handle window resizing and minimization.
- Check DirectX resource creation and presentation errors and report actionable diagnostics.
- Handle missing debug-layer support gracefully.
- Stop frame processing after shutdown and bound simulation time steps.
- Add keyboard and mouse input with focus-loss handling.

Acceptance: the application survives resize, minimize, restore, focus changes, and shutdown without crashes.

## 3. Render a playable scene

- Add shaders, vertex/index buffers, depth testing, and camera transforms.
- Render a ground plane, basic obstacles, and a placeholder character.
- Implement third-person camera rotation, follow behavior, and zoom.
- Port movement, sprinting, jumping, gravity, and collision behavior from the JS reference.

Acceptance: the player can navigate a small 3D test scene with predictable movement and camera behavior.

## 4. Restore the combat prototype

- Port health, damage, target selection, and enemy behavior.
- Implement a coherent first melee kit: strike, heavy strike, dash, and mend, with cooldowns and range checks. Preserve the JS bolt ability as a reference for a later ranged archetype.
- Implement visible feedback for attacks, damage, and death.
- Add a native HUD for player health, target health, and abilities.

Acceptance: the player can select and fight an enemy, use abilities, take damage, and heal.

## 5. Restore supporting interfaces

- Recreate the character, inventory, quest, and map panels from the JS prototype.
- Clearly distinguish interface placeholders from functional game systems.
- Define how menus affect input and simulation.

Acceptance: panels open and close reliably, display relevant state, and do not trigger unintended gameplay actions.

## 6. Build a small RPG vertical slice

- Define an original test location and a short playable objective.
- Add the minimum inventory, equipment, quest, and persistence behavior needed for that objective.
- Improve environment presentation, animation, and sound as the slice requires.
- Validate gameplay, stability, and frame performance before expanding scope.

Acceptance: a complete short gameplay loop can be played and its progress saved and restored.

## Working rules

- Record completed work and validation evidence in `progress.md`.
- Keep planned features separate from implemented and runtime-verified behavior.
- Keep generated files and machine-specific caches out of version control.
- Follow `AGENTS.md`: keep changes within the project, do not modify system files or settings, and obtain permission before downloads.
- Leave work uncommitted and do not push unless the user explicitly requests it.
- After each substantial development batch, provide ready-to-copy English commit text. The user performs the commit and push.
