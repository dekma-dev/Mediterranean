## Follow Iskra

After [freeing Iskra](#iskra-in-chains), open **M** and click a reachable piece of road. If she is resting at the orchard, call her back from **F8** first. Close the map and walk after the blue paw prints. Iskra stops at bends and waits up to five metres ahead. You keep control of movement and the camera.

- **Идите за Искрой** means she is following the marked route. **Искра ждёт вас** means she has stopped to let you catch up.
- Right-click the map or use **Убрать метку** to bring her back to your side. Selecting a quest without a pin leaves her at heel.
- If she finds a drop, press **E** to collect it. During pursuit she returns to you. She resumes the marked route when the way is clear.

For a short check in Dawnwatch, mark the far side of a cottage. Stop before the corner and then walk past it. The [manual checks](tests/manual-smoke.md#follow-iskra-0197) also cover lost sight and clearing the pin. From a Release build folder, run `NavigationTests.exe --escort-benchmark` for the street timings and `CameraControlsTests.exe --tusk` for the native atlas and recall tests.

## Iskra in chains

1. Complete [the Iron Tusker](#the-iron-tusker). An existing trophy counts. Open **F8** in Dawnwatch, on the farm, by the orchard fire or in the clearing. Click **К пленённой волчице** above the contract, then press **E** beside the wolf in the middle of the clearing. The tusks at the edge still start [Storm hunt](#storm-hunt).
2. Watch the trapper draw. Land a direct hit before he fires, or stand on the ground in the blue circle between him and Iskra. The circle turns green while you guard it. Once the bolt leaves his hand, only the circle can save her. Either defence snaps a chain.
3. The gold mark follows you. When it turns red, leave it. The trapper changes position after a successful defence. A missed defence wounds Iskra and leaves that chain intact. Two wounds end the attempt. Try again at the wolf after combat clears.
4. Break the third chain and attack the trapper. Watch for further marks if he recovers. Iskra joins you when he falls. No second bounty is paid.
5. Outside combat Iskra can point to one unclaimed drop up to 10 metres away along a clear path. Wait for the gold marker and press **E**. The normal inventory and reward rules apply. Use **F8 → Отправить в сад** to let her rest at Greyfield orchard and **F8 → Позвать Искру** to call her back when it is safe.

For a local check, run `WatchPatrolTests.exe` and `CameraControlsTests.exe --tusk` from the build folder. The latter drives both hunts and the rescue at two resolutions without opening a live profile. Look under `camera-controls-review` for `tusk-snare.png` and `tusk-wolf-*.png`.

## Storm hunt

1. Win [the ordinary hunt](#the-iron-tusker) once. After combat, press **E** at the trophy rack in the clearing. From Dawnwatch, Greyfield farm or the orchard camp, use **F8 → Ехать на грозовую охоту** to return. If the grain contract is on screen, use the travel strip below it.
2. Stand on a gold circle. When the lane turns green, wait. When it turns red, sidestep. During the rush the beast cannot turn. The small diagram follows the camera. The atlas stays north up.
3. After the crash, run to the blue circle by a different intact barricade. Stay inside until the crest passes. You can jump instead. The countdown estimates arrival at your current position. It changes as you move. Jump on the red cue with **Space**.
4. When the third barricade falls there is no shelter. Jump the wave. The beast is vulnerable after that surge. Move in for melee or finish a cast from a distance. If it recovers, keep dodging. The plates stay broken.
5. **F8** returns you to Dawnwatch after combat. The three marks on the rack stand for victory, breaking three plates without a wasted rush, and avoiding every contact. The record favours more marks, then a faster time. The first hunt pays once. Retries use real health and supplies. Leaving the clearing or dying preserves the original trophy and previous scores.

The optional `TEMPEST` save record keeps the last and best runs per hero. Saves made before the rematch was introduced unlock it automatically if that hero already has the tusks. Use the current executable for saves made during a rematch.

## The Iron Tusker

1. At Dawnwatch, open **F8** and click **Ехать на охоту**. With the grain cart open, look below its contract. The farm and orchard camp also offer the ride. On foot, look for the horn between three rows of sharpened stakes south of **Сад Серого Поля**.
2. Press **E** by the horn. The tusker targets you. The first stake is behind your character when you arrive by coach. Stay between it and the beast until the lane turns red, then run sideways across the lane. A red line stays fixed even if you turn the camera.
3. During the stagger, run to a gold circle in front of a different row of stakes. On the small diagram, green is your hero, red is the tusker and gold marks intact stakes. Stay inside the clearing. The tusker escapes if you leave.
4. Stay out of the red stomp circle or jump just before the expanding ring reaches its edge. Line up a second crash. Both plates must break before attacks deal damage. Then close for a melee strike or stay at spell range. The armour stays broken for the rest of the attempt.
5. Victory awards **70 XP and 26 gold** once per hero. The two tusks hang at the horn. Wait for combat to clear, then take the **F8** coach back. After a defeat, **Enter** returns to Dawnwatch. **Shift + Enter** can return you to a [lit camp](#trail-bread-and-return-fires) for one loaf. A new attempt restores all stakes.

The hidden DirectX 11 check `CameraControlsTests.exe --tusk` plays both hunts with a warrior at 1280×720 and a mage at 960×540. It writes stills under `camera-controls-review/tusk-*.png` in the working directory. It uses temporary hero snapshots and leaves the player's profiles alone.

## Trail bread and return fires

Complete [The grain cart](#the-grain-cart) and pick an oven. A hero who has already delivered the sacks can begin immediately.

1. Open **F8**. **Отметить деревенскую печь** or **Отметить печь дозора** places a waypoint. Walk to the village oven or use **К печи дозора** if you supplied the pass. The warm circle still heals when you are resting.
2. Stop in the circle and tap **E** to bake. As the white pointer crosses the gold band, tap **E** once. Repeat for each of the three passes. The second pass runs backwards. The pass oven has different timing. Each intact grain sack makes the band wider. A missed stroke costs one loaf. You can try again for free.
3. Wait for the last pass to end. The bag holds three loaves per hero. Leaving early cancels the whole batch and preserves packed bread. The oven does not heal while you work.
4. On **F8**, click a site under **Привалы** to mark the walk. To try the nearest farm camp, choose **Сад Серого Поля**, ride to Greyfield and follow the marker south. Press **E** by the cold fire and stand still for 1.6 seconds. Lighting a fire is free. It moves your return point only after the work finishes.
5. After a fall on the mainland, **Enter** returns to Dawnwatch and keeps your bread. **Shift + Enter** spends one loaf to recover at the lit camp. When the bag is empty or a return is unsafe, the village remains available. Baking more bread restores the option without another trip to light the fire.

**F5** and **F9** preserve the oven clock, resolved strokes, bread and the last completed camp. A partial fire needs relighting after a load. Previous saves need no conversion. Keep a separate copy if using older executables that predate the optional `OVEN` record.

## The grain cart

1. Finish [Lights on the farm road](#lights-on-the-farm-road) and collect payment from Iva with **E**. An existing hero with a paid escort can go straight to the cart. Open **F8** at the last lamp and pick **Собрать обоз**. From Dawnwatch use **Поехать за зерном** to reach the same cart.
2. At the axle, press **E** once. Run into the gold circle. When the mark turns green, keep your feet down and your hands free until the sack lands. You do not need to press a catch button. The first throw on the return trip corresponds to the last lamp on the way out. An earlier wound at that lamp reduces both the time and the catch radius.
3. On a miss, press **E** at the spilled grain. A torn sack still counts towards the delivery. If you fight, take a hit or stray too far while carrying, look for the flour back at the landing mark. Return to the cart and press **E** to load. Follow the cart to the next stop. If you lose sight of it, check **M**. It waits when you fall more than 7.5 metres behind.
4. After the third load, follow the cart into Dawnwatch. Open **F8**. **Печь в деревне** puts the oven near Iva's starting point. **Печь у ворот** supplies the south gate and requires payment for [The silent bell](#the-silent-bell). You can leave the decision open and finish the gate job first. **The choice is permanent for this hero.**
5. Stand still within 2.85 metres of the lit oven outside combat. Each full second restores 6 HP plus 2 HP for every intact sack, up to 12 HP. Moving interrupts the current second. Both choices unlock free travel on **F8** from Dawnwatch to the farm and back.
6. If you supplied the watch, select **К печи дозора** in Dawnwatch. The coach takes you directly to the hot oven even before the northern road opens. Use **F8** at the pass to return. Visiting the oven leaves your other orders and the bell result intact.

**F5** and **F9** preserve the throw, cargo, cart position and decision. Partial rest starts over. Older profiles still load. Once you start the cart, an older executable may reject the new `GRAIN` record. Keep a separate profile if switching between builds.

## Lights on the farm road

At the Dawnwatch starting point, press **F8** and select **Сопроводить Иву** at the bottom. You can also walk west past the quest giver, approach the lamplighter and press **E**. Begin on safe ground. Any class can take this job, including a new character with no trial records. Your current campaign quest stays active.

Follow the turquoise mark. Iva waits if you fall more than 6.5 m behind on the walk. At each post, move into the gold seal, keep your feet on the safe floor for at least **0.4 seconds** and hold your position until impact. The shield turns turquoise when ready. A jump or a step into red breaks the charge.

| Post | Where to stand | Warning |
| --- | --- | ---: |
| Village exit | Anywhere inside the circle | 3.65 s |
| Bend | On the outer band, clear of the burning centre | 3.25 s |
| Farm approach | In any of the four sectors between the red strips | 2.85 s |

If Iva falls, approach her, press **E** once and stand still for 1.3 seconds. Movement or combat interrupts treatment. After recovery the same post fires again. Lit lamps stay on. If you save during treatment, press **E** again after loading.

At the third lamp, press **E** beside Iva for 30 gold, less 4 per post where she was wounded. Multiple hits at the same post count once. A finished route stays lit. At [the south gate](#the-silent-bell) Iva can stop one completed alarm and buy four seconds before the next attempt. You can still cut the rope yourself. Finishing the escort after the gate contract leaves its original result intact.

**F5** saves the route, including a live volley or an unused signal. **F9** restores it. Existing saves need no conversion. Older executables may reject a profile saved after accepting the escort.

## Storm bell

Stand on safe ground and press **F7**, then **8** on either trials page. The first visit can be a rehearsal with a fresh hero. Win [The Last Peal](#the-last-peal) to unlock a scored attempt. **8** also works from the results of that fight, [Kair's cadence](#kairs-cadence) and [Crossed bells](#crossed-bells). The loadout comparison page keeps its usual number keys.

Kair has three wards and a 120-second clock. While the beams are amber, he follows your movement. At lock the red strips mark the final impact and violet stakes light at their ends. The thin golden blades turn toward those marks for 1.05 seconds. They stop 0.70 seconds before impact. Keep moving if you are in a red strip. Watch the jump indicator, then press **Space** to clear the floor pulse.

| Phase | Where to stand at impact | Time to hit |
| --- | --- | ---: |
| Turning blade | Step across the edge of the red strip | 5.00 s |
| Closing eye | Inside the gold circle, within 4.65 m of Kair and clear of both beams | 4.50 s |
| Breaking eye | Outside the gold circle, at least 5.25 m from Kair and between two spokes | 4.00 s |

Turquoise arrows point to the safe side. Keep inside the outer arena rim throughout. A single pulse can catch you on the burning floor, in a beam or on the ground. It costs one penalty even when several checks fail. The next sweep reverses if the ward returns during the same phase.

When the ward opens, close the distance or start a ranged attack. A diamond on the bar shows when your committed attack will arrive. An orange warning means the ward will return first. A projectile can leave your hand in time and still arrive late. The prediction assumes the attack continues and remains in range. Actual contact decides damage. Partial damage survives a returning ward.

Select a phase or response on the result screen. **R** opens battle review. Look for the shaded floor, final lanes, your jump and the green correction point. The point leaves room on both sides of a gap. The review distinguishes a late projectile from an unanswered opening. **E**, then **Enter** lets you play the moment again. **Y** toggles the earlier route. **Esc** restores the original review.

**F7** retries the current mode. **F6** returns to the campaign. Rehearsals grant no rewards. A scored victory keeps the best time and whether you have ever won without a mistake. Ore, rune ranks and Last Peal seals are unchanged. Existing saves load without a Storm record. An older executable may reject a save after your first scored Storm victory.

## Crossed bells

On safe ground press **F7**, then **7** on either page of the trials board. Any character can challenge Kair. The duel lasts up to 120 seconds and ends if you die or leave the ring. **F7** retries the duel. **F6** restores your campaign. This exercise grants no seals, ore, records or unlocks.

1. Wait for the amber beams to lock red. You have 1.75 seconds from lock to impact. Move into a gap, check that the first indicator turns green, then jump as the meter reaches the gold zone. The floor strikes everywhere at once. Jumping inside a beam still hurts.
2. Hit Kair while the turquoise bar lasts. Watch the remaining damage on the right. If the ward returns, damage already dealt stays on Kair. Clear the same pattern again to keep fighting. A very large hit stops at the next mark on his health bar.
3. In the last phase move away from the centre before the lock. The gaps widen toward the rim. A melee fighter can close in while landing. A ranged attack must reach Kair before his ward returns.

| Pattern | Safe direction after lock | Time to deal damage |
| --- | --- | ---: |
| Single beam | Across either edge | 5.00 s |
| Crossed beams | Diagonally between the two lanes | 4.50 s |
| Six spokes | Halfway between adjacent spokes | 4.00 s |

**Review a mistake.** Select a pattern on the result screen for its first pulse or select the first response to inspect the counterattack. **R** opens the full review. A green marker on a missed beam shows a nearby gap with room to spare. The distance to the marker can exceed the distance to the edge of one beam. The blue curve tracks jump height. Vertical lines show pulses and diamonds show responses. Red indicates a mistake. Use **Shift + arrow keys** to find another mistake. Press **E**, then **Enter** to try a contact again. **Esc** restores the original review.

**Compare with training.** Start [Kair's cadence](#kairs-cadence) with **F7**, **6**. From the results press **7** for Crossed bells or **5** for [The Last Peal](#the-last-peal) if unlocked. You can also return with **F6** and enter from the board. The comparison uses the first Fight pace attempt and the first double toll you face in each mode. It shows time to leave the beam, jump lead, time to hit and the dodge result. A dash means no corresponding event was recorded. Retrying with **F7** keeps the originals. Entering **6** again from the board starts a new comparison. Loading a save clears it.

## Kair's cadence

On safe ground open **F7**, then press **6** on either trial page. A new character can enter immediately. The separate scored duel on **5** still requires a Night Choir victory.

1. Let Kair track you. When the beam locks red, move sideways until the first check turns green. Stay outside the beam. In the first exchange, turquoise arrows point across both edges.
2. The small circle at your feet closes as the floor strike approaches. Press **Space** when it rises in sparks and you hear the second bell. With audio off, watch for the gold zone in the top bar. Both checks must be green at impact. Jumping when the beam first turns red usually lands you too soon.
3. When the shield breaks, land one hit before the turquoise arc runs out. A swing or a projectile still in flight earns no credit. Close the gap as you land or start a ranged attack in time for its travel.

| Exchange | Lock to impact | Impact to hit |
| --- | ---: | ---: |
| Measured | 2.15 s | 4.00 s |
| Fight pace | 1.75 s | 3.50 s |
| Rapid | 1.40 s | 3.00 s |

All three exchanges run even after a missed beat, unless you die or leave the arena. Land all three counters to pass. **F7** restarts the lesson. **F6** restores your campaign. Practice grants no ore, seals, records or unlocks.

Select the **tempo** on the left of a result row to inspect the double toll. Select the **counterattack** on the right to inspect the strike or its missed deadline. A failed dodge has no counterattack window. The first exit time starts at lock. The jump time counts back from impact. The review shows the margin at the exact check, so it can reveal a step back into the beam after an early exit.

Drag the graph or use the arrow keys. The blue curve tracks height above the floor, the gold line shows the required clearance and the gold tick marks the chime. **E** prepares the selected contact, **Enter** starts it, **Y** toggles the previous path and **Esc** returns to review. A retake never replaces the original result.

## The Last Peal

1. Enter the Copper bell with **F7**, **1**. Win, return with **F6**, then open **F7**, **Tab**, **Enter** and win the Night Choir. The three short rehearsals on the Choir page do not unlock the duels.
2. Return with **F6**. On either page of **F7**, press **5** or click **The Last Peal**. The fight uses your current gear and a single 120-second clock. Leaving the outer ring ends the attempt.
3. Break each ward with movement. When the armour flies apart, focus your attacks on the stunned opponent. Finish the duel before moving on.

| Opponent | Opening |
| --- | --- |
| Roan | Move close enough to trigger his cleave. Leave its reach or sector after he commits. A hit absorbed by a barrier still counts as contact. |
| Varg | Stand several metres from the centre. Jump just before the expanding red rim reaches you. The banner counts down to the rim at your current distance. |
| Kair | Let the amber lane lock. Step sideways past the red edge. Jump just before the descending cage meets the floor. You must be clear of the beam and airborne at the same instant. |

A clean first response earns a seal if you win the run. After a mistake you can still break the ward on a later warning. Seals accumulate across victories. The flawless mark requires all three in one run. Other combat hits still cost health. This challenge grants no ore. Use **F6** to return and **F5** to save the record with the hero.

Click a name in the results table to review that opponent's opening, or press **R** to browse the whole fight. Select a warning and press **E**. Before starting with **Enter**, hide the trail with **Y**. Clear the mechanic, press **Esc** to return to review and press **F7** to fight again. The table compares the opening, successful unaided practice and the next scored opening. A dash means no observation yet. **F6** clears that comparison.

## Practise a moment

For a quick test, enter Copper with **F7**, **1** and let Roan hit you. After victory or defeat, press **R** and use the arrows to select his attack. **V** shows how you got hit. **E** puts you back in the arena at the beginning of that attack. The clock waits for **Enter**. Try stepping sideways as the enemy swings.

| During practice | Action |
| --- | --- |
| Enter | Start or resume. From a result, prepare another attempt. |
| Y | Toggle the blue trace of your original movement. Gold marks where you stood at contact. |
| F7 | Reset this exercise, including the original viewing angle, health, shields, movement and ability timers. |
| E on a result | Prepare the next recorded loss or failed mechanic if one remains. |
| Esc or R | Return to the selected event in the review. |
| F6 | Leave the arena and restore the campaign. |

Practise an enemy swing, a brother's revival, the crucible, a wave, a seal, a crystal beam or an echo. Select the actual event marker to enable **E**. In a paired review you can use **Tab** to pick either recorded build before starting. The blue trace follows the original fight, including any mistakes. Hide it to check your timing.

The exercise stops on resolution. Compare health lost over the whole warning, including other incoming attacks. The verdict evaluates the selected threat. For example, a shield can prevent all health loss while the attack still connects. On a failed jump, check the missing height. On a missed seal, check the distance to its edge. Losing focus holds the exercise until Enter. Practice grants no ore, records or unlocks.

## Review a trial

Stand on safe ground, press **F7**, then **1** for Copper. Once the fight ends, press **R** or click **Battle review** on the right. A defeat works too. The review opens on the first failed mechanic, then falls back to the largest loss of health, the first playable warning or the finish.

| Control | Result |
| --- | --- |
| V | Watch the preceding three seconds. The last second plays at half speed. Press V again to skip to the selected moment. |
| E | [Practise the selected event](#practise-a-moment) with full combat controls. |
| Space | Play or pause. Playback briefly holds on contacts. |
| Left / Right | Select the previous or next event. Hold Shift to visit only health losses and mistakes. |
| Home / End | Jump to the start or finish. |
| Mouse | Drag across the health graph or select a stage at the top. |
| Tab | In a completed pair, show the other side at the same elapsed time within the stage, up to its last available moment. |
| Esc or R | Return to the result. Enter switches a paired build only from the result. |
| F7 / F6 | Retry the current fight or return to the campaign. |

The compass uses the atlas orientation. Follow the cyan trail to see the last three seconds of movement. Amber shows the area an enemy is preparing to attack. The red marks on the health graph identify mistakes or health loss. Blue marks indicate absorption without health loss or a mistake. Read the selected contact above the totals for its entire stage. A rune's absorption is included in the shield total.

The review is available for the four bell fights, Choir lessons and paired attempts. It stays in memory until you leave. A retry replaces only the active side. Reviewing the other side never equips its items.

## Compare two loadouts

On safe ground, press **F7** and then **4** to open the proving forge. Start with **Enter** for a quick comparison of Fortitude and Momentum with Watch chime. This is a practice fight. Both runs start from the same campaign checkpoint and give no ore, records or unlocks.

| Keys on the comparison page | What changes |
| --- | --- |
| 1, 2, 3, 4 | Select an unlocked fight from Copper through Night Choir. |
| 5 and 6 | Cycle the temper and rune for A. |
| 7 and 8 | Cycle the temper and rune for B. |
| Tab | Return to the trial board. |
| Enter | Start A. After a result, switch to the other side. |

The three item portraits show which worn pieces the forge will use. Worn Fortitude pieces take priority, followed by armour and finally the weapon. A loan gives an untempered item its first forge step. Existing finishes keep their grade. **As equipped** leaves every item alone. For a rune comparison, set both sides to the same temper and choose two different runes. **No engraving** provides a baseline. Loaned runes use your current rank.

The small card under the combat tracker shows the active side. A negative checkpoint time means you reached that point earlier than the other run. Copper through Iron split at wave changes. Night Choir splits after the cantors and the last crystal. The result shows the time spent in each completed stage. Armour reduction happens before shields. The rune share is already included in total absorption. Health lost counts damage even if you later heal it.

**F7** restarts your current side and keeps the opposite result. **F6** returns to the campaign and clears both results. Your previous gear, rune, supplies and health return. Saving during a trial writes the campaign checkpoint. To earn a reward, start a regular fight from **F7** with **1**, **2** or **3**, or use **Tab** and **Enter** for Night Choir after winning Copper.

## Night Choir

### Rehearse one mechanic

On safe ground, press **F7**, then **Tab** to open Night Choir. Choose a rehearsal below the diagram with the mouse or **1**, **2** or **3**. These exercises are available before Copper. **F7** restarts the same lesson. **F6** restores the campaign, including the previous engraving and supplies. The lessons award no ore, unlocks or personal records.

- **1 — Duet.** The lesson lends you Stormstep. Hit a cantor, press **Tab** and hit the other. Hold **V** and wait for two targets on **T**. Press **T** while both are alive. The result uses the actual contacts of a single invocation. Three hits on one cantor still count as one voice.
- **2 — Crystals.** Stand between the boss and a crystal. Hold your position until the beam turns red. Move sideways to the turquoise marker before impact. Repeat for all three crystals. A crystal can break even if the beam hits you, but only a clean break counts towards the lesson.
- **3 — Echo.** Escape the red strip. Enter the next gold circle and hold it for 0.75 seconds to start another warning. Dodge all three beams. The diamonds show each outcome in order. The full boss fight keeps running independently of your position.

The moving arrow and minimap marker are training aids. Movement and damage checks still use normal combat controls.

### Full encounter

Open **F7** on safe ground. Choose **Night Choir** above the three metal cards. The white dot in the animated diagram is your hero. The diagram is available immediately. Win the Copper bell once to enter the fight. **F7** during the encounter retries the same challenge. **F6** takes you home with your original supplies, health and equipment.

1. Defeat the two cantors. For an optional Duet, use **F4** before entry to engrave Stormstep. Hit one cantor, switch targets with **Tab** or the right-hand tracker, then hit the other. Let them approach each other. Hold **V** to check the jump. When the counter on **T** reads 2, press **T**. Both cantors must actually take damage from the same invocation. A shared Skyfall or Vigil also works. A successful Duet interrupts the surviving singers and exposes them.
2. Kair is immune while any crystal remains. Move between him and a crystal. A raised shaft of light and a ring on the minimap confirm alignment. When the lane turns red, step sideways within 1.65 s. Stay inside the outer ring. Jumping cannot clear this beam. A miss costs time but leaves every remaining crystal available for another attempt.
3. Each crystal destroyed without taking the beam grants a barrier worth one sixth of maximum health, rounded up. This bonus stops at half health. After the third break, Kair is stunned for four seconds and exposed for seven. Attack immediately. Watch for red lanes across the entire arena as well as Kair's own attacks.

Finish within 150 seconds. The first victory grants six ore. Completing a Duet and winning in the same attempt grants three more once, even on a later run. Leave with **F6** and save the campaign as usual. This encounter does not grant Silver or Iron rune ranks.

## Rune invocations

1. Win the Copper bell through **F7** and return with **F6**, or earn two ore in the campaign. Open **F4** and engrave one rune outside combat.
2. Follow the attack hints to complete its sequence on a real enemy. Watch chime needs a successful counterattack. The first ward alone gives no charge. Dummies and sparring cannot bank an invocation.
3. Hold **V** or hover **T** beside the action bar to preview the footprint, current targets or next lightning link. The number on the button counts prospective targets. Press **T** or click the button. The two existing rows keep all their slots. A charge lasts 12 seconds. Completing another sequence refreshes it to 12 seconds, up to one charge. The eight-second cooldown starts on use. Diamonds count the remaining impacts and the bar fills toward the next one.

| Engraving | T action | When to use it |
| --- | --- | --- |
| Emberbrand | Skyfall | Target an unshielded enemy within 16 m. The meteor lands at its original position after 0.68 s. Enemies within 3.6 m take 115% of heavy damage. Survivors are exposed for 4 s. |
| Stormstep | Forked current | Select a foe within 16 m. The first bolt lands after 0.12 s. Two more follow at 0.24 s intervals. Each deals 32% of heavy damage and slows for 2 s. A jump to a different enemy within 6 m adds 50% to that hit. An isolated foe can take all three. |
| Watch chime | Vigil | Drop a circle at your feet. Every 1.25 s after the first pulse, another pulse strikes foes for 24% of heavy damage and restores 4% of maximum health to you if you are inside. Stay within 3.25 m or step back in before the next of three pulses. |

Watch enemy movement and cover. The preview is a snapshot. A target change after casting cannot move a meteor or redirect the first bolt. Each jump uses the last impact position. An invalid starting target leaves the charge available. On the trial report, shield hits count primary attacks against protected enemies. Exposure counts time with at least one living, unshielded foe exposed, even if multiple enemies are exposed at once. Active damage and effective healing appear separately from passive damage and absorption. Entering a new wave clears pending pulses. Only your engraving is saved.

## Foundry runes

Press **F4**, choose **I → Forge → Runes**, or open **Runes** on the F7 board. Earn two ore from any combination of first searches and campaign rewards, or win the Copper bell. The total ever earned counts, so investing ore at the forge does not lock the runes. Out of combat, click **Engrave** to bind one rune. Choose another to replace it, or click the equipped card's button to remove it. Swaps cost nothing.

| Rune | How to use it | Rank I / II / III |
| --- | --- | --- |
| Emberbrand | Alternate damaging abilities. A → B → A works. Repeating A will neither advance the chain nor buy more time. The third hit applies three seconds of exposure. | Extra damage equal to 50 / 65 / 80% of heavy strike |
| Stormstep | Hit once. Step 2.5 metres from that position or attack another enemy. The next valid hit calls lightning and slows the victim for two seconds. | Extra damage equal to 30 / 40 / 50% of heavy strike |
| Watch chime | Hit twice to raise a six-second ward. Land another attack to return twice the damage the ward absorbed. Any unused protection remains until the ward expires. | Ward equal to 10 / 14 / 18% of maximum health |

Silver unlocks rank II and Iron unlocks rank III for all three runes. The cards show the amounts for your current equipment. Moving a spell between keys also moves its rune hint. Look for the coloured diamond on a ready attack and a bright border for the final hit. The badge below the portrait shows the remaining window. Sequences expire after six seconds without a qualifying step.

Use **F7** to compare builds. The end screen lists discharges, direct extra damage that reached enemies and damage absorbed by the rune. It excludes excess killing damage and later attacks against exposed enemies. The rune stays equipped across saves. Charges, wards and unfinished sequences do not.

## The Bellfounder's Trial

Enter the world and press **F7** on safe ground, or choose **I → Forge → Trials**. Select Copper to start. Winning unlocks Silver, then Iron. The limit for all three waves together is 180, 160 or 140 seconds. Each wave begins with two seconds to read the arena. The outer ring turns red when you get close. Crossing it ends the attempt.

1. **Sworn brothers.** Click the two health bars on the right to switch targets. Weaken both, then kill them within 7.5, 6 or 4.5 seconds of each other. If the bond heals, the fallen brother returns at 45% health.
2. **The living crucible.** Draw both guards into the moving circle. Wait until it locks in red, then sprint out. Catching both in one blast breaks both shields and wounds both guards. Finish anyone exposed. Repeat for any guard still under a shield.
3. **Varg the Bellfounder.** Stand several steps from the centre. Press **Space** just before the fire crosses your feet. When the turquoise seal appears, run inside and stay until the countdown ends. A jump and a seal each break one distinct plate. If you miss one, try again on the next cycle. Once both plates are gone, attack during his stun. A successful seal also grants a ward.

In the arena **F7** restarts the same difficulty. **F6** leaves and returns you to the campaign with your original health, supplies and camera. Outside the arena **F6** still opens the gate drill. A trial uses your current build and gear. Beating a difficulty for the first time earns 2, 4 or 6 ore respectively for the [forge](#frontier-forge). Replays can improve your best time and earn a flawless mark. This mark counts mechanic mistakes, so a hit from a normal attack does not disqualify you.

Press **F5** to save the result. Saving inside the arena writes the campaign and earned records. **F9** loads the saved campaign outside the arena. An unfinished run cannot be resumed.

## Equipment and trophies

Press **I** and choose **Trophies**. The number next to the bag counts available pieces. A gold diamond marks an unclaimed reward, a tick means owned, and a coin means sold. Click a piece to inspect its source, progress, class weapon type, price and comparison. Use **>** to jump to another available reward. Use **Collect trophy** to put the selected item into the bag. Right-click the item to equip it. Use **C** and **Try on** to compare several pieces together without changing equipment.

| Colour | Quality | Examples and first sources |
| --- | --- | --- |
| Grey | Poor | Search the first fallen raider or beast with **E**. |
| White | Common | Starting equipment, the third raider and third distinct beast. |
| Green | Uncommon | The patrol, the anchor, the quartermaster and the wolf hunt. |
| Blue | Rare | Two frontier chapters, three pack leaders, village defence and four hunting contracts. |
| Purple | Epic | The Black Sail raid, all six leaders, eight frontier chapters and the drowned quay. |
| Orange | Legendary | First Light after Korda and Heart of the Tide after Sevran's case. |

Corpse rewards go straight to the bag if they fit. Collect deferred items and campaign rewards under **I → Trophies**. Searching a respawned beast again does not advance the count. A green arrow means an upgrade with no loss to the three displayed combat stats. The comparison includes set bonuses that would be gained or lost. Two pieces activate the first bonus and three activate the second where listed. The orange pair grants +2 basic and +4 heavy damage together.

**G** cycles non-grey weapons in quality order. An unarmed hero draws the best available non-grey weapon. Grey equipment can still be equipped manually. Sort merges potions and orders gear by descending quality. Unequip a piece before selling it. Use the shelf switch under **Buyback** to reach sold trophies.

### Frontier forge

Open **I → Forge** (**Кузня**) out of combat. Select a worn piece in the top row or an item in the bag. Click a colour to see the total ore cost, the required milestone and the projected combat totals with that piece equipped. The diamond marks the current grade. The gold frame marks the preview. Only **Temper** spends ore. A stored piece stays in the bag.

| Target | Ore from previous grade | Unlock any one route |
| --- | ---: | --- |
| White | 1 | Available immediately |
| Green | 2 | Available immediately |
| Blue | 5 | Complete the patrol or search a pack leader |
| Purple | 9 | Complete Black Sail, finish eight frontier chapters or search three different leaders |
| Orange | 14 | Collect Korda's bounty or search all six leaders |

Jumping from grey to orange costs 31 ore. A piece that starts orange accepts a single masterwork for 6 ore. Upgrades retain the original set and class weapon type. **Precision** favours basic strikes, **Momentum** favours heavy hits and **Fortitude** grants one point of armour with further bonuses to heavy hits. Up to three pieces may carry Fortitude, including gear in the bag. Select the current upgraded rank to switch paths for free. Hover **Return ore** to preview a full reset. Confirm to restore the original item before selling it.

Each distinct raider or beast yields 1 ore on the first successful search. Pack leaders yield 3 instead. Each completed hunting contract gives 2 and each frontier chapter gives 1. The patrol gives 2, the anchor 3, Black Sail and the drowned quay 5 each, Salt Cutters and the Tide Ledger 10 each. First victories in [the Bellfounder's Trial](#the-bellfounders-trial) add 2, 4 and 6 ore for Copper, Silver and Iron. The forge uses the character's saved history, including eligible milestones on existing saves. Ore takes no bag space.

## The Tide Ledger

From a build directory containing both executables, run

```powershell
.\TideLedgerTests.exe --prepare-preview
.\RPGNative.exe --ledger-preview
```

Preparation keeps existing files in `ledger-preview`. Brann and Marek begin after the public warning. Iria and Linn begin after the decoy. The separate roster keeps these saves away from normal characters. To start from the campaign, finish [Salt Cutters](#salt-cutters) and take the passage from **F8** at the lighthouse or Dawnwatch.

1. Walk up to the pilot and press **E**. Question the two fishers or inspect both cargo seals. Read the clues in the tracker or **F8**. Match the number of lanterns and the pennant colour. Each distinct false accusation costs 15 gold from the final payment.
2. Ring the bell. Draw the red pool away from the gold seal. When the red circle stops following you, leave it and stand on the gold seal through the impact. Reflect both bolts.
3. Enter the blue eye for the incoming wave, then leave the centre before the return wave. Strike while Sevran is exposed. Leaving the court resets the fight and keeps the investigation.
4. Take the ledger west to the court for 315 gold or east to the fishers for 180 gold and three field doses. Both choices give 375 XP and unlock the legendary chest piece. **Q** consumes a field dose before a regular draught and restores up to 80 health.
5. Open **I → Trophies** for both pieces of the Crown of Tides. **F8** offers passage home.

## Salt Cutters

**Quick start from a built game directory** (with CMake tests enabled)

```powershell
.\SaltCuttersTests.exe --prepare-preview
.\RPGNative.exe --reef-preview
```

Build both targets in the same configuration. Preparation plays through the previous contracts and creates four characters at the chart table. Brann is a Warrior, Iria a Mage, Linn a Scout and Marek a Priest. Existing saves in `reef-preview` are kept. F5, F9, character selection and key assignments use that separate folder. To try the other route, choose a different hero or reload the starting checkpoint before saving.

**Campaign entry**. Complete [The Glass Light](#the-glass-light). At the chart table press **E** and choose the orders. Close **F8** and walk west to the north wheel. If you already sent orders, use the lighthouse boat from Dawnwatch and head straight to the wheel.

1. **Обнародовать карту** starts the pursuit at the wheel with **E**. **Подать ложный сигнал** lets you use **E** at the wheel, then at each marked gun in either order. Return to the wheel and signal the pilot. The boom takes the first cutter.
2. Approach the marked gun on the north edge. The white notch leads the mast by the shell flight time. Press **E** in the green band. On the flagship, wait for the gun to reload, then shoot the second mast. A missed pass brings the same boat back. Walk south out of the battery area to pause the pursuit. Resume at the wheel.
3. When three cutters are secured, ring the bell just south of the wheel with **E**. Click Korda's row or target him in the courtyard. Press **Space** when the moving chain turns green. Two clean jumps tear off both clasps. Keep jumping to interrupt Korda while using your normal attacks. Leaving the circle or dying resets the duel and keeps all three captures.
4. Return to the pilot at the chart table and use **E** for 340 XP and 224–264 gold. Each missed pass or failed jump costs ten gold, capped at forty. Use **F8** for passage home.

## Spellbook and travel checks

### Choosing a gameplay frame limit

The game defaults to 60 FPS. From the folder containing the Release executable, run `.\RPGNative.exe --fps 120` for a high-refresh monitor or `.\RPGNative.exe --windowed --resolution 1280x720 --fps 30` to request a lighter session. The available limits are 30, 45, 60, 75, 90, 120, 144, 165 and 240. The override lasts for one launch and leaves the saved launcher preferences untouched. VSync stays on, so the actual rate depends on display refresh, available GPU time and CPU work. Character selection stays at 30 FPS.

Use `.\RPGNative.exe --profile-session .\session-performance.txt --fps 120` to measure a foreground session. Exit normally after running the same route at both limits. The report records the DXGI presentation path and the requested rates. Compare frame intervals, the number above 33.334 ms, and the time in Present. A frame limit by itself cannot improve a GPU-bound scene.

### Skills and frame timing

Press **N** to open **Умения** on the left while moving. Use the wheel over the list or the arrows to page through eight skills at a time. **Все** includes future skills in unlock order. **Изученные** shows unlocked skills. **Нет на панели** counts unlocked skills without a key. Select a row for its effect, combat tip, range and cooldown. **Описание и вехи** opens the full description, timing, targeting and related upgrades. For attacks with a suggested chain, read the keys below the three icons. Click an icon to inspect that step without casting. **К списку умений** returns to the list.

Hover over **+** for a preview of the first available slot, then click to bind. Select a missing skill and click an empty slot to assign a specific key. Drag onto an occupied slot to replace it. The missing list advances as you fill gaps. Click a bound attack in either row to inspect it. Use **Снять с панели** for the indicated key or right-click an individual slot to clear it. Other bindings stay intact. Clicking a potion while editing does not consume it. Keyboard combat controls remain live. Future skills can be inspected before their unlock level.

**Вехи** shows all three disciplines. Select an available node to compare the affected stats. **План развития** edits a draft. Pick a final talent to highlight all missing prerequisites, see their total cost and add the whole path. Removing an ancestor also removes its dependent nodes. Paths that exceed five points cannot be added. **Проверить план** opens the comparison and confirmation screen. Planning spends no live points. Switching tabs cancels an outstanding confirmation. Use **F5** to persist the changes.

**F3** displays the measured gameplay frame rate and the longest interval in the last completed one-second window. The lower rows keep the latest delay of at least 50 ms, its world coordinates and CPU timings in milliseconds. The draw group includes frame setup. Present can include VSync. GPU queue wait measures time before sampling input. The top GPU value is the latest available measurement. When the engine waited for a queue slot, **GPU in blocked slot** shows the work submitted to that slot. It may be one submission older than the CPU work in the same interval. Otherwise the lower reading follows the submitted scene. Enable F3 before travel to include both shadow passes combined, opaque geometry, sky and effects with HUD. Dots indicate an unavailable or pending reading. Changing character or interrupting focus resets these counters.

To reproduce the route check, build the `NavigationTests` target and run `NavigationTests.exe --field-benchmark` from its output directory. The command measures three routes per starting location. Coordinates are in metres. The results describe pathfinding time in milliseconds. Use **F3** or `--profile-session` for the actual game frame. Compare the same resolution and build configuration.

For a repeatable DirectX route, build the **CameraControlsTests** target and run `CameraControlsTests.exe --province-walk` in its build folder. This optional mode uses a hidden 1920 × 1080 window with VSync, 15 warm-up frames per route and 1,500 measured frames per route. It steers from the village to the reed beds, customs pier, southern court and northwest corner. It opens N while running, jumps, cycles targets and tries attacks. The console reports each destination, arrival tick, frame percentiles, worst position and counts above the time thresholds. The simulation runs at a fixed 60 Hz. The harness does not play audio or include the native window message pump and game frame limiter.

For a real-time test run `CameraControlsTests.exe --province-session` from the build directory. This separate mode drives the four trips through the engine loop with a hidden 1920 × 1080 window, message dispatch, frame pacing and a muted XAudio2 output. It saves `province-session.txt` in that directory. It starts directly in the world, so inspect the first frame separately. A hidden window can have different presentation timing from a foreground game.

To isolate the long frame seen near Mirestead (−91.7, 90.3), use `CameraControlsTests.exe --mirestead-session`. Each of the four runs heads northwest and turns the camera at the corner. The result goes to `mirestead-session.txt`. Repeat with a foreground session to check the effect of the real window and save.

#### Province lighting

From a Release build directory, run `.\ShadowCacheTests.exe --province-light` on the same GPU used for play. This compares nine frozen 1920 × 1080 views, including three camera positions along the Mirestead approach. Each line reports the image difference in 8-bit channel values followed by two sets of GPU times in milliseconds. The first uses the village footprint and the second uses the province footprint. Both pay for updating the light field. Compare **full** for the total cost, **opaque** for the main geometry pass and **setup** for the work before shadows. Real movement and pacing are measured separately by the session test above.

#### Graphics startup and queue waits

Use an x64 Release build. Finish other builds on the same drive before timing a run. Run the following commands separately from the build directory.

```powershell
.\FrameAdmissionTests.exe --mesh-pages
.\FrameAdmissionTests.exe --mesh-pages-reverse
.\FrameAdmissionTests.exe --upload-series
.\CameraControlsTests.exe --province-session
```

The first two commands compare the original submission path with compact geometry and overlapped texture uploads in both orders. Each checks raw pixels and triangle counts in seven 1080p views and twelve 960 × 540 paired actor close-ups. The reported medians exclude readback and warm-up. World CPU time covers the game render call. For close-ups the host measurement includes pose submission and Present. GPU time comes from asynchronous timestamps. A value of -1 means no GPU samples were available.

The upload series creates eight renderers in the same process. Discard the first pair, then compare the three remaining runs per mode. `Paged=0` keeps wide indices for large meshes and delays texture uploads. `Paged=1` uses the normal game path. The timer covers renderer initialization only. Use a separate process launch to investigate cold file access.

For real travel, inspect `province-session.txt` or launch the game with `--profile-session` and exit normally. **Startup from Initialize** separates graphics, terrain, scenery and visible-only steps such as the roster and audio. It excludes executable loading before engine initialization. Process faults include soft faults. Process read bytes do not account for all mapped-file traffic. Geometry preparation includes texture uploads performed between meshes, so adding decoder duration would double-count parallel work.

**GPU capacity stalls** records the twelve longest queue waits with the submitted frame ID and any available GPU passes. The wall interval and wait are measured on the host. The GPU duration covers the full submission, part of which can overlap earlier CPU work. An unavailable timestamp stays unavailable after device replacement.

#### First view after choosing a hero

Run a Release session with `--profile-session` and enter the world. Check **Completed world entries** and **Last world entry**. The latter starts after the Entering banner is submitted and ends when the first world Present returns. It includes time spent away from the window. The submit, GPU wait and Present measurements cover only those calls. Earlier loading, the roster and the first input deadline are separate.

**Entry far shadow hits / rebuilds** shows whether the selected view reused the province depth map. Dynamic shadows and the near cascade are drawn for the actual character. **Entry GPU frame** becomes available after subsequent frames return a complete set of timestamps. GPU timings overlap CPU work, so do not add the two together.

For repeatable 1920 × 1080 checks, build `FrameAdmissionTests` in Release. Run these commands in separate output folders or keep the two reports after each run.

```powershell
.\FrameAdmissionTests.exe --world-entry
.\FrameAdmissionTests.exe --cold-entry
.\FrameAdmissionTests.exe --direct-entry
```

The first two use a temporary saved hero, the roster and Enter. The cold control skips drawing the scene under the Chronicles art. Both use the same GPU completion check. Direct entry bypasses the roster. These hidden tests omit sound initialization. Alternate the order and close unrelated graphics workloads before comparing.

In `world-entry.csv`, row zero measures the time from Enter (or the start of the direct loop) to the first gameplay input. Rows 1–89 cover consecutive input intervals. GPU columns identify the preceding submitted frame. Empty timings mean that no complete result had arrived. `world-entry.txt` contains the matching device and session report. Hidden windows do not measure scanout or physical input latency.

#### Audio and background CPU

Use `RPGNative.exe --profile-session session-performance.txt` from a Release directory for a real session. Stay in character selection, enter the world, walk beyond the village, start a fight and mute both volume controls for a few seconds. Restore the original volumes and exit normally.

The session report compares three windows of at least one second each. **Highest worker load** ranks the combined CPU time of threads other than the game loop. **Highest audio quantum** ranks the most expensive mixer processing pass. **Longest frame in complete windows** shows the load during the longest frame interval covered by a complete window. Each row gives its first and last frame, the slowest frame ID, interval and GPU queue wait. Match that ID to **Worst active intervals**. A partial window at the end of play or before a focus change can appear only in the per-frame list.

A value of 1,000 CPU ms per second corresponds to one fully occupied logical processor. Worker CPU already includes audio. A coincident peak alone cannot identify which thread caused it. Transitions between character selection and play, lost focus and clock resets start fresh windows. For `--province-session`, the console reports snapshot restore and path search time separately per leg. Check those costs when a slow frame coincides with a route reset.

For a repeatable sound-only test, build and run the Release test target from the repository root.

```powershell
cmake --build build-ninja-release --target AudioFrameTests
.\build-ninja-release\AudioFrameTests.exe --profile-mixer
```

This requires an audio endpoint. The program mutes its own mastering voice while running the real mixer. Each of five scenes uses 180 updates at 60 Hz after settling the fades. Compare the same scene across several runs, alternating build order on an idle machine. Use **process** minus **main** for other thread cycles. **quantum_peak_p50_p95_max** summarizes 30 per-window maxima sampled every 100 ms. **active** averages the source count at those boundaries. Check submitted cues and glitches too. The [XAudio2 counters](https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/ns-xaudio2-xaudio2_performance_data) and process cycle counters have separate scales.

When both controls reach zero, XAudio2 can keep reporting its final processing pass while stopped. Verify the muted interval with the active source count and worker cycles. Use `CameraControlsTests.exe --province-session` to measure the mixer alongside world rendering. The hidden graphics benchmark alone does not start XAudio2.

#### Driver worker CPU time

On NVIDIA adapters the renderer requests [restricted internal threading from Direct3D 11](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_create_device_flag). It keeps the normal thread-safe device interface. Other adapters keep their default behaviour. The request applies to this device only and does not edit driver settings.

Use a Release directory. Close other game instances, let builds finish and run both commands, then repeat them in reverse order with fresh output names.

```powershell
.\RPGNative.exe --benchmark-suite-1080p-driver-default reference.txt
.\RPGNative.exe --benchmark-suite-1080p game.txt
```

1. Verify **D3D11 internal threading optimizations** in each report. The reference uses normal driver behaviour. The gameplay path reports **restricted** when the requested flag is active. If both say **driver default**, the two runs cannot measure this change.
2. Compare **Process CPU time** with **Main thread / other threads** across all four workloads. Each value is CPU time divided by 600 frames. Concurrent workers can consume more CPU time than the wall duration of a frame.
3. **Worker** rows show the end frame of a 60-frame window, OS thread ID, entry module, kernel time and user time in milliseconds. The peak is the sum across active workers in one window. Short-lived threads can exit between samples. Use the process total for inclusive cost. A module identifies the thread entry point only.
4. Compare **First frame / warmup peak**, **CPU frame** and **GPU observation** separately. Check median and p99, then verify movement with `.\CameraControlsTests.exe --province-walk`. Restricting internal driver work can trade some parallelism for lower CPU usage.

Thread snapshots run only during the hidden workload suite. It uses the current process and writes reports and captures in the chosen directory.

#### Scenery rendering

From a Release build directory, run these two commands on the same adapter with other builds and games idle. Repeat in reverse order to check for warm-up effects.

```powershell
.\RPGNative.exe --benchmark-suite-1080p-full-scenery full.txt
.\RPGNative.exe --benchmark-suite-1080p filtered.txt
```

Both modes keep the far shadow cache. The first replays all scenery records and uses general vertex shaders. The second uses the gameplay renderer. Compare the four pairs of PNGs, triangle counts, **World queue preparation**, **GPU observation** and **Main thread / other threads CPU**. World queue preparation is a subset of the CPU frame and ends before submission to Direct3D. A shorter GPU queue wait can also mean the CPU took longer to feed the GPU.

To isolate each change, run `.\ShadowCacheTests.exe --scenery` and `.\ShadowCacheTests.exe --rigid`. Both compare nine 1080p views after checking that the reference image has settled. Expect zero changed channels. In the first test, **still ms** and **orbit ms** each show median CPU preparation time for full replay followed by filtered replay. In the second, **full** is the mean GPU time for the entire frame, first with general shaders and then with rigid shaders. Both tests alternate submission order.

#### Character rendering and memory

From the Release directory run `.\RPGNative.exe --benchmark-suite-1080p skin.txt`. Compare the four PNGs and **GPU observation p50 / p95 / p99** against the previous build on the same device. Include combat and the equipment window. For movement across four regions, run `.\CameraControlsTests.exe --province-walk` and check the last two stall counts for each destination.

**Mesh upload counts** gives the vertex, skin and two index counts. **Skin weight table rows / stream and table bytes** reports the shared row count and the combined allocation for all skinned vertices. Each vertex costs eight bytes and each stored row costs sixteen. These bytes are already included in **Immutable mesh bytes**. Compare **Peak working set / commit** with **Working set / private MiB at end** to separate the startup peak from memory still in use after all four scenes. The capacity hints in `Renderer::CreatePipeline` can grow for larger collections.

#### Live session reports

For a play session report, run `.\RPGNative.exe --profile-session province.txt` in the build directory. Choose a character, visit the problem area, then exit normally. In `province.txt`, check **World areas** for intervals over 50 and 100 ms. Match the frame IDs under **Worst world locations** to **Worst active intervals** for the update, audio, begin, render and presentation times. A guidance search is a walking-route request by the HUD. Enemy AI work is included in the update time. The report omits inactive intervals and writes only on exit.

**Scene preparation for worst frames** uses the same frame IDs. Read each row from left to right for publication and camera, static and local scenery, quest encounters, actors and effects, then HUD and any draw submission triggered while preparing it. These are elapsed milliseconds on the render thread. The last three fields give the thread's CPU time and the process-wide changes in page faults and read bytes. Thread time can be rounded to zero for short intervals. A page fault can be satisfied from memory. Treat these as clues. A value of −1 indicates an unavailable counter.

**GPU world passes** groups asynchronous DirectX timings by where the frame was rendered. Setup, far and near shadows, opaque surfaces, sky and the remaining effects and HUD are in milliseconds. Compare the total with the active frame interval. GPU and CPU work can overlap. Missing or incomplete timestamp samples are skipped.

To compare the general and specialized surface shaders, run `ShadowCacheTests.exe --surfaces` in the build directory. This alternates both paths in six frozen views. Each line prints changed colour channels, peak channel error, sample counts and average opaque and total GPU milliseconds for the general path followed by the specialized path. Use a quiet GPU for timing.

Run `ShadowCacheTests.exe --visibility` to alternate full submission and conservative culling on the same frozen frames. Expect zero changed colour channels at all six locations. The skipped upload count includes static objects already covered by cached depth. The three triangle counters cover offscreen shadow draws, offscreen scenery in the colour pass and duplicate wide shadows inside the full-detail region. The last count can drop to zero on steep ground when the renderer cannot guarantee coverage.

The workload report separates the final working set and private bytes from the process peaks including startup. The working set counts resident pages. Commit includes private allocations that may be outside RAM. These figures overlap and should not be added together. GPU mesh storage appears separately under `Immutable mesh bytes`. Use the same assets, resolution and driver for comparisons. Check the slowest frame intervals during travel as well as the GPU median in the workload suite.

The adapter section now includes the desktop refresh setting and the [DXGI memory budget](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiadapter3-queryvideomemoryinfo) for each segment group. Each workload also records local and non-local process usage and budget after measurement. Treat these as snapshots. Shared system capacity is a hardware limit, not measured consumption. On integrated graphics, local memory can itself use system RAM. Keep the two groups separate and compare them with their respective budgets. Unsupported queries report unavailable.

## The Glass Light

Finish [Black Sail](#black-sail) by launching the skiff. Use **F8 → Отплыть к маяку** at the anchorage, in Dawnwatch or at the infirmary. To try both approaches separately, run `ConvoyPlay.exe` and open page four. These characters use the isolated `convoy-playtest` roster.

| Hero | Decision carried forward | First task |
| --- | --- | --- |
| 26 · Судебная печать | Orsen went to trial | Turn left at the pier. Use **E** at the sealed door and install the lens on the west side of the tower. |
| 27 · Три фонаря | Orsen joined the watch | Count lanterns over the eastern posts. Use **E** at the matching keeper, then at the east socket. The regular campaign uses your own evidence to set the count. |

1. Follow the local chart north. Stand on the landward side of the wheel and press **E**. The camera frames the shoals once. You can still orbit.
2. Wait until the white needle enters the gold band. The band turns cyan. Press **E** once. Wait for the vessel to finish turning. Repeat for the other two buoys. Stepping away returns the vessel to its last completed turn. Resume at the wheel.
3. Ring the bell with **E** and click **Картограф Вейр** in the tracker. Move to the gold circle shown on the floor. It turns cyan while you are inside. Stay through the flash. Repeat to break the second mirror, then attack between pulses. Keep catching the light to interrupt Veyr. Leaving the arena or dying resets the duel and keeps the ship in port.
4. Open the charts with **E** at the eastern table. Publish the chart or signal a decoy. Your choice, the reply boat and the signal colour persist. The payout is 310 XP and up to 218 gold. Each mistimed signal or missed pulse costs 12 gold, up to 36 total.
5. Use **F8** to return to Dawnwatch. **M** shows the whole province. The water between harbour and island is impassable on foot.

For repeatable captures, run `SpellMotionReview.exe light-keeper-film --keeper-film` or `SpellMotionReview.exe light-docket-film --docket-film` in the build directory. Each run records an MP4, a frame log and fifteen stills. Use `--keeper` or `--docket` with a separate output folder for stills only.

## Black Sail

After [Black Tollhouse](#black-tollhouse), open **F8** at the arrest site, Dawnwatch or the field infirmary. Choose **На борт «Чёрного паруса»**. The regular campaign uses the verdict already in your save. The alternate starts in `ConvoyPlay.exe` use separate heroes.

| Profile | Starting point | How to free the gunners |
| --- | --- | --- |
| 24, page 3, Судовая опись | Orsen went to trial | Read the inventory on the left with **E**. Check the brass marks on the three hatches. Open the two indicated holds in order. The earlier evidence determines the sequence. |
| 25, page 4, Тайный пароль | Orsen became an informant | Give the password to the sentry on the right with **E**. Sprint to the outer hatches and cut both ropes with **E** in 8.5 seconds. Either side can go first. A timeout returns the guard. |

1. Use **E** at the wheel to ring the bell. Click Captain Runa's row to select the boss. The tactical plan shows the two moorings and the current mortar aim. The white mark is your character.
2. Stand on either gold ring. Wait for the target to turn red and sprint clear of its 2.75 m radius. Once locked, the shell takes 1.55 seconds to land. A broken chain lets one gunner fire for 84 damage. Repeat on the opposite side.
3. Both chains must break before your direct attacks can hurt Runa. The mortar now marks two points mirrored about the deck centre. Leave both circles. Lure Runa into either blast to interrupt the attack and gain a damage window.
4. Use **E** by the skiff at the bow. The rescue pays 285 XP and 195 gold. A failed diversion or a mortar hit costs 10 gold, up to 30 total. Retreat or defeat lets you retry at the bell with both gunners free.

For native captures, run `SpellMotionReview.exe ship-inventory --inventory` or `SpellMotionReview.exe ship-password --password`. Use `--inventory-film` or `--password-film` with a separate output folder to also record the run with event audio.

## Black Tollhouse

After [Salt Mill](#salt-mill), open **F8** at Lea's cot or in Dawnwatch and choose **В погоню за Орсеном**. For a direct start, run `ConvoyPlay.exe` and turn to page three. Each test hero has already handed in the mill receipt. The regular campaign uses your own decisions.

| Slot | Hero | Evidence at the barrier |
| --- | --- | --- |
| 21 | Ордер дозора | Present the warrant at the centre post with **E**. The garrison absorbs the first volley if you are in the open. |
| 22 | Свидетель | Talk to the keeper on the west side with **E** when the moving light leaves him. |
| 23 | Книга пошлин | Copy the freight ledger on the east side with **E** in darkness. |

1. Follow the rails to the release lever. Press **E**, sprint to the west brake and press **E** again. Cross the tracks and pull the east brake with **E**. You have 7.8 seconds in total. If the lift escapes, try again at the release lever.
2. Wait for the carriage to stop. Challenge Orsen with **E** at the gate. Select his row on the right. The small plan faces north. White marks your position, red marks Orsen and the firing tower, and blue marks the shadow behind the shield.
3. Reach the shadow before the timer ends. Keep Orsen outside it to stagger him for 2.15 seconds and make him vulnerable for 3.5 seconds. Both sides can use cover. The first two salvos come 5.25 seconds apart, then the towers fire every 4.15 seconds. Retreat and defeat reset the duel while keeping both brakes locked.
4. Approach the prisoner by the carriage. Press **E** to question him. **F8** reopens the verdict. Choose **Отдать под суд** for 165 gold or **Завербовать** for 135 gold and the password. Each escaped carriage or direct volley hit costs five gold, capped at fifteen. Either route pays 240 XP once. The next voyage is planned in the roadmap.

For native captures use `SpellMotionReview.exe toll-warrant --warrant`, `SpellMotionReview.exe toll-witness --witness` or `SpellMotionReview.exe toll-ledger --ledger`. The command `SpellMotionReview.exe toll-film --toll-film` also records the witness route with event audio in `toll-film/Black-Tollhouse.mp4`.

## Salt Mill

In the campaign, turn in [Drowned Quay](#drowned-quay) at Lea's cot. For a direct start, run `ConvoyPlay.exe` and turn to page three. **Печать соли** in slot 19 has the shipping log. **Голос шлюза** in slot 20 has the keeper's testimony. Each profile saves independently in `convoy-playtest`. The two heroes in slots 17 and 18 still start at the quay.

1. Open **F8** beside Lea or at Dawnwatch. Choose **На Соляную мельницу**. Walk up the paved road to the three bays.
2. With the log, match the gold notches on the right to the brass bars above one case. Open it with **E**. With the testimony, ring three bells with **E** in the displayed order, counting west to east. The largest bell sounds lowest. A wrong note restarts the phrase. The tuning fork from the infirmary affects the seal or the melody.
3. Turn the small wheel with **E**. Click Radek's row on the right to target him. Enter the gold valve and stay grounded inside the ring for 0.92 seconds. The bottom gauge fills as the pressure timer runs down. Once the ring turns blue, you can leave. If time runs out before it locks, get clear of the red strip.
4. Reverse two jets to tear off both clamps. The next discharges cross the floor in two directions every 3.84 seconds. Lock another valve to stun Radek and leave him vulnerable, or dodge the cross and keep attacking. A retreat past the outer ring resets the wheel fight. The solved puzzle and penalties survive.
5. Read the receipt with **E** by the chest under the waterwheel. Choose **Сохранить печать** for 150 gold or **Спасти две дозы** for 115 gold and two strong doses. The first three wrong answers or damaging jets each cost five gold. Choose **Полевой лазарет** in **F8**, then speak to Lea with **E** to receive 220 XP and the adjusted payment once.
6. If you saved the doses, use **Q** when injured to recover up to 80 HP per dose. A right-click on a regular potion stack still restores up to 40 HP. Both share a three-second cooldown.

For the two scripted DirectX reviews, run `SpellMotionReview.exe mill-cargo --mill-cargo` and `SpellMotionReview.exe mill-bells --mill-bells` from the build directory. Each writes twelve stills and a time series in `mill.csv`. The second review deliberately takes a jet hit. Run `SpellMotionReview.exe mill-film --mill-film` for a 24 fps gameplay recording of that route with event sounds. The movie is written to `mill-film/Salt-Mill.mp4` without touching player saves.

## Drowned Quay

Use [ConvoyPlay](#relief-convoy) and turn to page three. **Морской гром** in slot 17 carries Thunder. **Тихая бухта** in slot 18 carries Refuge. Both start beside Lea. Either hero can take either route. In the normal campaign, return the fork after [False Call](#false-call). Older completed saves can depart from the infirmary or Dawnwatch.

1. Open **F8** and choose **Отправиться по карте Леи**. Walk to the torn sail, read the marks with **E** and choose a route. **F8** reopens the choice at the wreck. The choice stays with this save.
2. **Отмель**. Find the first gold ring to the northwest. Cut each chain with **E** during the first 6.6 seconds of the 13-second tide. Shelter on foot in any ring before the white line reaches red. Crossing in deep water slows you. The crest deals 23 damage in the open. This route leaves Veles alone.
3. **Сигнальная башня**. Stand inside the ring east of the wreck. Tap **E** each time the moving indicator enters the gold band. Three successful signals summon the Reef Singer alongside Veles. The tower hits guards caught in breakers for up to 55 damage. Finish them yourself.
4. Turn the capstan with **E**. Click a guard on the right. The ruler runs from west to east regardless of camera rotation. Move the white marker into the blue band and stay there until the wave passes you. The opening alternates west, east and centre. Lure the guards into the white water. Thunder exposes them for four seconds on a safe crossing. Refuge heals up to 24 instead. A direct hit deals 35 damage before defence. Leaving the outer ring resets only the fight.
5. Free the keeper on the north pier with **E**. Take **Полевой лазарет** in **F8**. Return the log or bring the witness to Lea with **E** for 190 XP and 115 gold. Each of the first three hits from the tide or breakers costs ten gold. Previous rewards and the fork remain intact.

For a scripted review, run `SpellMotionReview.exe quay-ford --quay-stills` or `SpellMotionReview.exe quay-tower --tower-stills` from the build folder. Use `SpellMotionReview.exe quay-film --quay` to record the approach across the flats, fight and return. These modes create local captures and a CSV without changing a profile.

## False Call

Launch [ConvoyPlay](#relief-convoy) and open the second page of the separate roster. **Три склянки** in slot 15 has all three medicine cases. **Пустой обоз** in slot 16 has none. Both have collected the wagon payment. Existing profiles stay intact. In the regular campaign, collect the [Dawn Trail](#dawn-trail) reward first.

1. Open **F8** in Dawnwatch. Choose **Прочесть накладную**. Walk to the rescued driver near the south barricade. Press **E** to question him. Take the field infirmary coach from his testimony. You can do this after taking every draught.
2. Walk east of the wagon to Lea's cot. Press **E**. Choose **Убежище** to heal up to 28 health per shattered bell or **Гром** to deal 42 damage to Miron per bell. You can change your choice in **F8** while near Lea before a fight.
3. Walk east to the gold circle behind the western bell. Press **E**. Click Miron's row on the right to target him. His shield blocks direct attacks. Put a bell between yourself and Miron. Cyan means the beam is aligned. When the lane turns red, step out sideways. You have 1.42 seconds. Repeat at the two other bells.
4. Attack once all three bells break. Lure Miron into his own red echo and get out before it bursts. The strike exposes him for 4.5 seconds. Leaving the outer stone ring resets the attempt and keeps your tuning.
5. Return the fork to Lea with **E** for 170 XP and 90 gold, reduced by eight gold per missed beam down to 66. **F5** and **F9** preserve locked aim, health and shattered bells. The reward can only be collected once.

For a scripted DirectX capture, run `SpellMotionReview.exe ward-film --ward` from its build directory. Use `--ward-stills` for Thunder or `--refuge-stills` for Refuge with an empty wagon and a deliberate miss. Use different output directories to keep both sets of images.

## Dawn Trail

Start [ConvoyPlay](#relief-convoy) and open page two of its separate roster. Select **Ясный рассвет** for both routes or **Один огонь** for the damaged west lamp. These are fresh starts in slots 13 and 14. The preview preserves existing saves. In a normal campaign, finish [Last Vigil](#last-vigil), collect the night watch payment and open **F8** in Dawnwatch.

1. Choose **Свести лучи** to use both lit gate mirrors. Press **E** at each one in either order. Follow the crossed beams. Entering the camp stuns the guards and briefly exposes them.
2. Alternatively, choose **Идти по колее**. This works even with only one light. Inspect the red cloth, broken wheel and satchel in order with **E**. On the west side of camp, stand at the red handle and pull with **E** when a pillager enters the larger amber circle. Only enemies caught inside are stunned. The rope can catch both at once.
3. Select the two enemies in the right tracker or directly in the world. After they fall, go to the wounded driver and press **E**. He waits for you to choose a plate at each fork.
4. Stand on a plate and press **E** once to call him. Blue is clear. On red, keep your feet on the plate for at least the last 0.85 seconds before he arrives. The gold bar tracks his walk. The second bar tracks the brake. Leaving or jumping releases it. Both last plates are armed. A missed brake costs one case. The driver can still get home with none.
5. The driver walks through the final gate himself. Stay within 21 m. Falling back from the fight resets the two guards. Abandoning the escort returns the driver to the cart for a fresh crossing. Neither changes the night pay. **F5** and **F9** preserve clues, combat, the current crossing and the brake.
6. Return to the village standard and use **E** at the scout for 150 XP and 46 gold plus 14 per intact case. After payment, visit the driver between the gate lamps and the village. Press **E** once per remaining case to collect a healing draught. Issued potions can be used, sold and bought back normally.

Build `SpellMotionReview` for reproducible captures. Run these commands from the directory containing the executable.

```powershell
.\SpellMotionReview.exe .\dawn-wagon --wagon-stills
.\SpellMotionReview.exe .\dawn-trail --trail-stills
.\SpellMotionReview.exe .\wagon-film --wagon
```

The mirror run saves all three cases. The wheel track run deliberately steps off the second spring. Both record stage changes in `wagon.csv`. The movie includes the normal HUD and game cues at 24 fps.

## Last Vigil

**Fast start.** Build [ConvoyPlay](#relief-convoy) and pick **Два огня** or **Без припасов** on page two. These heroes have delivered two crates or none. The ordinary campaign reaches the same point by [unloading the first cart](#the-first-load). Use **F8** in Dawnwatch to reopen the order sheet. Loading an older completed delivery also works.

1. Choose supplies. Each oil charge absorbs one missed shot automatically. One repair kit restores all three segments of a lamp, even a dark one. With two crates you can take one of each. Without crates, choose the single watch button. You can change the allocation before the fight.
2. Walk through the south gate and press **E** beside the small brazier. Fight the axeman and watch the ground. The red circle marks the next target. Follow the chevrons from your feet. East and west are world directions and swap sides on screen when the camera turns.
3. Step into the circle. When it turns gold, use **E** between attacks during the last 1.55 seconds. Once the mirror glows blue, you can leave. The returning shot exposes raiders in sight for five seconds and stuns them for 2.4 seconds. Keep moving out of the captain's uninterruptible tempest.
4. Press **E** at a damaged lamp outside the marked circle to use a kit. There is a six-second break after the first three shells and the death of the axeman. Then the captain and archer arrive with four faster shots. Click their rows in the tracker to target them. Killing the patrol does not cancel incoming fire.
5. Stay within 17 m of the brazier. If you retreat, die or lose both lamps, return to the brazier to retry with your original supplies. Your cart payment and siege result are safe. **F5** and **F9** preserve the committed shot and mirror state.
6. After both patrols and seven impacts, return to the scout at the village standard. **E** collects 135 XP, 40 gold, four gold per surviving segment and three per reflection. A perfect watch pays 85 gold.

For a repeatable local capture build `SpellMotionReview`. Run `.\SpellMotionReview.exe .\vigil-stills --vigil-stills` or `.\SpellMotionReview.exe .\vigil-film --vigil` beside the game executable. Both write selected frames and a CSV. The second also writes a 24 fps video with game cues. The scripted run deliberately spends one oil charge and one kit, then earns five reflections.

## After the bell

Collect the siege payment in [Dawnwatch under siege](#dawnwatch-under-siege). For a shortcut, start [ConvoyPlay](#relief-convoy) and go to the second page of its separate roster. The two new heroes have already survived the siege. Use **F8** to read the work order and **E** near the speaker to accept it.

| Playtest hero | Gate at the end of the siege | Assignment |
| --- | --- | --- |
| Балки дозора | 28% | Look south for Yasen at the workbench, on the village side of the west post. |
| Свет дозора | 100% | Speak to the wounded scout by the village standard. |

**Below 70%** — Fill a bucket at the blue trough between the houses. Carry it to either burning post and use **E**. Refill and put out the other fire. Walk south past the gate, press **E** beside a wrecked ram and tow its beam back to the post on the same side. Get the runners close before securing the brace. Either side can go first. Bring the second beam back and report to Yasen.

**70% or higher** — Start at the lamp immediately outside the gate. Use **E** and walk to the gold mark on the ground. Keep the beam aligned for just over a second. You can turn the camera freely. If you drop the lens, take it again. Follow each lit beam to the next lamp. After three locks, open the chest with **E** and return the pass to the scout.

Both orders pay 95 XP and 42 gold once. **F8** opens the sawmill route from the village. Take the coach back from the mill whenever you are free of combat and cargo. Existing stops remain available.

### The first load

At the sawmill, look west of Boris for the lantern on the handcart. Use **E** nearby to hitch it. Walk west along the timber road and turn north between the two gateposts. The gold circle is inside the village. Approach it until the cart clears the gate, then press **E** to unload. The base fare is 24 gold. Each optional crate adds 12. Look for green marks on the map on either side of the road, get close to the crate and use **E** before unloading. Unloading finishes the job, even with no crates.

Away from crates and the delivery point, **E** parks the cart. Jumping, fighting or leaving the road area can also unhitch it. The cart and its cargo stay at the last safe position. Walk back and press **E** to continue. In the earlier repair job an interrupted bucket or beam must be collected again. **F5** and **F9** preserve the job, including a cart in motion. See the [capture and test commands](docs/blender-assets.md#after-the-bell-review).

## Dawnwatch under siege

Finish [The broken seal](#the-broken-seal) and collect the scout's payment. For an immediate playtest open [ConvoyPlay](#relief-convoy) and select one of the three siege heroes. These are separate saves.

| Hero | Seal | Powder | What to try |
| --- | --- | --- | --- |
| Оборона ворот | Yes | 2 | Divert the marksman, save the powder for waves two and three. |
| Без пороха | No | 0 | Time the free chain shots to stop the ram before impact. |
| Приказ капитана | Yes | 0 | Divert the raider to face the marshal with only his ram. |

1. Save with **F5** before choosing an order at the village. Open **F8**. With a seal you must choose **II** or **III** to send one escort away. Without a seal, rally the watch. The choice lasts through retries. **F9** restores your last manual save.
2. Follow the road south to the horn between the blue standards. Press **E** outside combat to begin each wave. The watch repairs up to 20 gate points between waves and restores up to 35 health when you start the next one.
3. Click the ram or an escort in the tracker to attack with normal abilities. Press **E** next to a winch between attacks. The west winch always fires chain. The east winch uses saved kegs first, then switches to chain. Both share one 6.5-second reload. The bolt takes 0.55 seconds to arrive.
4. Chain deals 52 damage, cancels the current windup and stops the ram for 2.2 seconds. Powder deals 145 damage and stops it for 0.7 seconds. Leave the red circle to avoid the blow. A hit still costs the gate 22, 29 or 36 points by wave. The marshal has his own attacks, so watch his facing.
5. If the gate falls or you leave the fight, return to the horn. After death press **Enter** first. The horn restores that wave's starting gate and powder. Earlier victories stand. For treatment between waves, return to the village and use the infirmary coach in **F8**.
6. After the third wave, find **?** at the village standard. Press **E** to receive 120 XP and 45 gold plus one gold per four surviving gate points, rounded down.

[Capture and review the siege](docs/blender-assets.md#dawnwatch-under-siege-review).

## The broken seal

Finish [Night crossing](#night-crossing) or use the fifth hero, **Сломанная печать**, in [ConvoyPlay](#relief-convoy). To compare routes, save with **F5** before choosing a battle. Use **F9** to return to that save.

1. Walk towards the green or rust-coloured standard at the village entrance. The wounded scout stands beside the lantern. Press **E** when the scout prompt appears. The keeper across the street has a separate campaign.
2. Choose a lead in **F8**. **M** shows the press and the next set of tracks. Changing the tracked lead leaves both clues intact.
3. At the cart west of the road, press **E**. Click a brass ring or its button to rotate it one step. Align all three bright marks with the arrow at twelve o'clock. A completed seal opens the western ambush. You can walk away and return with the partial alignment saved.
4. For the eastern lead, walk over three sets of glowing footprints south of the stall. Press **E** at the chest to take the fuse. This opens the yard defence.
5. Use **F8** to pick **Western ambush** or **Defend the yard**. The choice commits the expedition. Walk to the marked location. Each plan can use evidence from the other lead.
   - **West** — Stand on the far side of a blue loop. The captain has to step into it. A snare interrupts his attack and briefly exposes him. The recovered fuse gives you a second loop.
   - **East** — The short and long fuses burn for 5.5 and 10.5 seconds. Move within two metres of each keg and press **E** between attacks. Get out of the red circle before an explosion. The restored seal diverts the guard. Killing the fire raiser does not stop the timers.
6. Report to the scout under the question mark. The watch pays 85 XP, 35 gold, an extra 10 gold for both clues and either 10 gold for the captain or 5 per saved keg. Saved kegs move beside the village standard.

The campaign and rehearsal remain separate. After a defeat press **Enter** to recover, then follow the objective back to the site. Resolved kegs and triggered snares stay resolved.

## Night crossing

1. Deliver the [relief convoy](#relief-convoy). Return to the field infirmary from a watch stop with **F8**, or start **ConvoyPlay** below and enter as **Ночной дозор**. Save before leaving to compare outcomes. At the tent, open **F8** and choose **Night crossing**.
2. Lead the scout and his companion along the blue trail. Stay within eight metres and in sight. Wait for them if they fall behind. Clicking a guard in the tracker selects him. Attacking calls him into battle.
3. The amber sectors sweep across the route. Press **E** near the pair to cover the lantern before a sweep reaches them. Walking in the dark costs breath. Open the lantern in a gap to recover breath and speed. Stepping within 2.45 metres of a lookout risks discovery even in the dark. Each guard has a separate awareness bar. Breaking detection in time drains it.
4. On alarm, the scout waits until you defeat the alerted guard. After a defeat press **Enter**, then **F8** at a watch stop to rejoin the group. At the end of the blue trail stand next to the pair and press **E** outside combat to board the coach. The survivors remain beside the Dawnwatch entrance. The return pays 60 XP plus 40 gold, less 10 for each alerted post.

Night lighting applies to the mission area during the crossing. The ordinary campaign continues in daylight. [Recording commands and lighting notes](docs/blender-assets.md#night-crossing-review).

## Relief convoy

**Campaign.** Finish [Northern orders](#northern-orders). If you are back in Dawnwatch or at the south gate, take the northern coach with **F8**. Save at the lit beacon before choosing a road. Older saves with a lit signal qualify. The contract is once per hero.

**Immediate playtest.** In a testing build, run these commands from the repository root.

```powershell
cmake --build build-ninja-release --target ConvoyPlay
.\build-ninja-release\ConvoyPlay.exe
```

This optional executable has its own character list beside the executable in `convoy-playtest`. It creates only missing starter slots. The first three level-two mages have already earned the signal. Their names reflect the beacon colour. A fourth mage, **Ночной дозор**, has delivered the convoy and can start the night crossing immediately. The fifth, **Сломанная печать**, is back in Dawnwatch after the rescue. Choose a hero, enter the world and press **F8**. Use **F9** to go back to your last save. **F5** updates that character's playtest checkpoint. Normal campaign slots are separate. Passing `--verify` to ConvoyPlay provisions and reads back the roster without opening a window.

| Hero | First ambush | Time to first launch |
| --- | --- | --- |
| Синий огонь | The password diverted the second guard | 4.3 s |
| Зелёный огонь | Interception bought time against two attackers | 5.5 s |
| Янтарный огонь | The post was alerted and both enemies are ready | 2.45 s |

1. Take the woodland road for 35 gold or the ridge for 45. Both pay 75 XP. In the woods the cart moves faster and the second slinger gives you 2.9 seconds. On the ridge a reaver guards him and you have 3.8 seconds. Follow the lamp within nine metres. The driver waits if he loses sight of you.
2. At the first halt, click the slinger in the tracker. Damage him before release to draw his attention. If the fire is already in flight, step onto the dashed line ahead of the bolt. The line turns green when you cover the cart. A hit on the hero deals 9 damage before mitigation. A hit on the cart costs 5 gold up to 15 for the whole trip. Three hits in one ambush break the axle.
3. Defeat both waves one at a time. After each fight press **E** near the wagon and stay still for 0.55 to 2.2 seconds. The driver secures the cargo and dresses your wounds once. A worse hit means less healing. Repairs restore the wagon's integrity but lost freight still reduces your pay. If you die, press **Enter** and rejoin via **F8** from a watch stop once safe.
4. Press **E** again at the tent to deliver the medicine. Afterward you can take the coach from any watch stop to the infirmary. When wounded and out of combat, stand near the cart and press **E** for two seconds of treatment. Movement cancels treatment. The station stays open after reload.

## Northern orders

1. Recover the ledger in [The silent bell](#the-silent-bell). A previous save with a paid gate contract also works. **F5** here gives you a checkpoint before the choice. Close any panels. Press **F8** at the south gate or in Dawnwatch and choose **Northern road**. You can also mark the atlas from safe ground away from the route and walk there.
2. Walk towards the hanging lantern. The courier sets off within six metres. Click his tracker row to select him. Pick a tactic in the world.

| Approach | What to do | Result at the post | Reward |
| --- | --- | --- | --- |
| Follow | Keep the mark in the green band, ideally 7 to 10 m behind him. He looks back twice. Stay within earshot at the hall until the bar fills. | Both guards withdraw. The fire burns blue. | 60 XP and 35 gold |
| Intercept | Land a hit before he reaches the hall. If he spots you, you still have until he reaches the captain. | Fight the courier on the road and the captain at the hall. The fire burns green. | 60 XP and 30 gold |
| Alert | Let the fleeing courier arrive, miss the exchange or attack the captain. | Fight both guards. The fire burns amber. | 60 XP and 20 gold |

3. If the bell sounded, give the courier an extra metre. For a quiet win, keep him in sight for 2.4 seconds on the road and listen from a safe distance within 10 metres for 2.2 seconds during the six-second exchange. Losing the trail still lets you finish through combat. Against the captain, step clear of the circle or move across the aimed strike.
4. Approach the brazier by the watch hall. Press **E** once and stand still for 1.35 seconds. If interrupted, press **E** again. The signal pays once. **F8** now connects Dawnwatch, the southern gate and the captured outpost. At the outpost, use it within six metres of the fire. Travel requires safe ground outside combat.
5. To try another route, load the earlier checkpoint with **F9** before overwriting it. A save during pursuit resumes the courier's journey. A save during the final interaction keeps the outcome and requires a fresh signal.

## The silent bell

1. Enter the world with a new or existing character. Close other panels. Press **F8** or click the order below the quest tracker. The contract pays once per character. The main quest remains available.
2. On safe ground within eight metres of the Dawnwatch starting point, select **Main road** or **Western trail**. Otherwise you can accept the contract on foot outside the pass and follow the atlas. Clear a personal waypoint first if it takes precedence. Open **F8** again to switch tracking.
3. On the road the lookout needs 3.2 seconds of continuous sight. Break sight behind the wall, kill him or interrupt his cast. A successful interrupt buys four seconds. A completed alarm calls one extra guard from the north after 2.5 seconds. The right panel shows the countdown and lets you select a visible opponent.
4. On the western trail approach the hanging rope and press **E** once. Stand still for 1.2 seconds. Damage or movement cancels the cut. Pull the Reaver around the corner while the lookout stays at his post.
5. Defeat the remaining guards. Follow the marker to the desk by the eastern hall and press **E** to take the ledger. Both routes pay 40 XP and 15 gold. Avoiding the alarm adds 10 gold. Near the gate, wait for pursuit and recovery to end, then open **F8** to travel home.

F5 and F9 preserve completed work, the alarm and any approaching reinforcement. An interrupted cut starts over. **F6** opens the separate practice encounter. Use it to rehearse before committing to the contract.

## Testing mixed encounters

Launch `RPGNative.exe` and enter the world. Close other windows in the game and stand still outside combat. Press **F6**. After two seconds of preparation, two sentries attack at the gate. Click either portrait row on the right to select a visible opponent. The warning rows at the top let you select a caster directly. **Ctrl+Tab** cycles active warnings.

Defeat both within 60 seconds and stay within 11 metres of the entrance. Try interrupting the caster or retreating left once the cast starts. **F7** restarts from the same setup at 75% health. **F6** restores your position, camera, inventory, health and campaign. Saving in a drill writes the suspended campaign. Loading it leaves training. Press F6 again for a new attempt. See the [gate capture guide](docs/blender-assets.md#gate-drill-review).

Character creator update (2026-12-04): the current Release game is build-ninja-release/RPGNative.exe. The verified MSVC Debug game/PDB are also available in build-local/Debug (built through Ninja in this session). Create a character and use the appearance arrows at the bottom of the right column to access all four pages. Set scar depth separately after selecting Cheek or Brow; both can coexist. New appearance settings use save version 26; existing saves migrate automatically. Details and regeneration instructions: docs/blender-assets.md. After cloning, the creator.meshes runtime archive must be hydrated by Git LFS before building; it is covered by .gitattributes. Blender is not required to build or run the game.

Current frame admission and profiling (2026-12-03): restart build-ninja-release/RPGNative.exe for play or build-local/Debug/RPGNative.exe for debugging. GPU capacity waits now precede input sampling and yield to window messages. Existing quality, VSync and 60/30 Hz presentation limits remain unchanged.

To record a real play session, run from the project directory:

```powershell
.\build-ninja-release\RPGNative.exe --profile-session D:\Mediterranean\session-performance.txt
```

Exit normally to write the report. Compare World and Character selection separately. "GPU capacity before input" is waiting before the input snapshot; "Input snapshot to prepared scene" and "Input snapshot to Present return" describe CPU age of that frame. "Admission deadline lateness" exposes missed presentation deadlines. These values do not measure display/scanout latency. See docs/frame-admission-2026-12-03.md for checks, controlled-delay evidence and limitations.

Current camera revision (2026-11-18): restart build-ninja-release/RPGNative.exe for play or build-local/Debug/RPGNative.exe for Visual Studio debugging. Hold LMB over the world for free look; hold RMB to turn the champion with the camera. LMB preserves travel heading, and releasing it does not redirect a running character. A stationary click selects an actor on release; dragging keeps the previous target. Trees, roofs, walls and awnings may hide the hero without auto-zooming; terrain protection and wheel zoom remain. This supersedes the prop-collision/retraction instructions in historical entries below. See the first tests/manual-smoke.md checklist.

Current action-bar revision (2026-11-18): restart build-ninja-release/RPGNative.exe for play or build-local/Debug/RPGNative.exe for Visual Studio debugging. Default Full HD buttons are now 81 pixels wide. Esc -> Action bar size adjusts 80-120% and saves immediately. Use 1-0 / Ctrl+1-0; drag to rearrange and right-click to remove. See the first tests/manual-smoke.md checklist. Old review-directory executables mentioned in historical notes below are snapshots, not the current play build.

Character-stage reference revision (2026-11-06): this pass uses isolated outputs because development sessions were writing the shared build folders. Start build-learning-review/release/RPGNative.exe for the checked play build, or build-learning-review/debug/RPGNative.exe for native debugging. Select Create character / Battle arts to inspect the open stage, class animation/effects, drag rotation and wheel zoom. In combat compare Released/Interrupted cast receipts. Restart an already running game. Rebuilding the regular Visual Studio solution includes these source changes. See docs/learning-material-reference-pass.md and the first manual smoke checklist.

Four-class target response (2026-11-06): restart build-ninja-release/RPGNative.exe for play or build-local/Debug/RPGNative.exe for Visual Studio debugging. Compare basic/heavy hits on training posts, directional enemy reactions, bow tension/contact, frost/arcane sound and Priest gold contact vanes. Check repeated jumps immediately after landing. Audition: build-class-impact/bow-frost-arcane-before-after.wav (33 seconds; bow, frost, arcane, before then after per group). See the first tests/manual-smoke.md checklist.

Four-class combat presence (2026-11-06): restart build-ninja-release/MediterraneanLauncher.exe for play or build-local/Debug/RPGNative.exe for debugging. Compare Warrior wide cuts with overhead strikes, Scout string-hand follow-through and Twin/Crossfire launches, Mage heavy pressure bursts and Priest heavy gold lances. Repeated effects now use a tail-aware mix. The first tests/manual-smoke.md checklist covers acceptance; the 32-second build-combat-presence/four-class-tail-mix.wav compares old/new mixing for Warrior, Scout, Mage and Priest (four seconds old, four seconds new per class). Existing characters and bindings remain compatible.

Four-class release and repeated attacks (2026-11-05): restart build-ninja-release/MediterraneanLauncher.exe for play or build-local/Debug/RPGNative.exe for debugging. Compare Warrior Strike/Reverse cut and guard absorption; Scout repeated aimed/twin/fanned shots and evasion; Mage fire/frost/arcane releases and Thermal rupture; Priest offensive tails and completed-healing arches. Existing characters, spell timings and bindings remain compatible. See docs/four-class-combat-audio.md and the first checklist in tests/manual-smoke.md. New 24-second audition: build-combat-expression/four-class-repeated-attacks.wav (Warrior, Scout, Mage, Priest, six seconds each).

Four-class signatures (2026-11-05): restart build-ninja-release/MediterraneanLauncher.exe for play or build-local/Debug/RPGNative.exe for debugging. At level 10 compare Mage Falling star / Frost bloom / Firestorm, Priest Absolution / Sanctuary strike, Scout Fanned arrows / Piercing shot and Warrior finishers. Build class reserve before signature/level-10 abilities; existing characters and bindings are preserved. The first checklist in tests/manual-smoke.md covers this pass. Audition: build-signature-combat/four-class-signatures.wav (Warrior, Scout, Mage, Priest).

Four-class impact and cadence (2026-11-05): restart build-ninja-release/MediterraneanLauncher.exe for play, or build-local/Debug/RPGNative.exe for Visual Studio debugging. Spell phases now light nearby ground/armor; Warrior/Scout body weight, differentiated attack sounds and offensive technique buffering are active. See docs/four-class-combat-audio.md and the first checklist in tests/manual-smoke.md. New audition: build-four-class-impact/four-class-combat.wav.

Audio recordings (2026-11-05): rebuild RPGNative and restart the executable. The 51 effect variations and three recorded scores are embedded automatically; no manual asset copying or external codec is required. See assets/audio/CREDITS.md and tests/manual-smoke.md. AudioTests exports short four-class auditions; RecordedAudioTests checks the actual compressed music decoder with muted output.

## Current four-class audio and combat (2026-11-05)

Restart `build-ninja-release/MediterraneanLauncher.exe` for play. Visual Studio
debugging uses `build-local/Debug/RPGNative.exe`. Character selection now has
its own music; check sound sliders before comparing Mage, Scout, Priest and
Warrior attacks at a practice dummy. Existing characters and bindings are kept.

`AudioTests` writes short class auditions and complete music previews into its
build directory. See `docs/four-class-combat-audio.md` and the first checklist
in `tests/manual-smoke.md` for the four combat opportunity triggers.

## Current cast preparation and attached recovery (2026-11-05)

Use `build-ninja-release/MediterraneanLauncher.exe` for play or
`build-local/Debug/RPGNative.exe` for Visual Studio debugging. Restart an
already running game to load the rebuilt code.

Compare Mage elemental charges, Scout heavy aiming and each class's
recovery/protection. Move immediately after completion: the brief pulse must
follow the character. Cancel a timed cast with movement/jump/Escape; no false
completion should appear. Existing hotbar bindings and spell rules are kept.
See `docs/casting-and-recovery-effects.md` and the new manual smoke checklist.

## Current projectile and hostile release effects (2026-11-05)

Restart through `build-ninja-release/MediterraneanLauncher.exe` for play;
Visual Studio debugging uses `build-local/Debug/RPGNative.exe`. Both targets
include the new release/flight/contact revision. An already running game keeps
its old code until restarted.

Compare Mage fire/frost/arcane/thermal releases, Scout arrow variants and
Warrior reverse/crossed cuts. Fight the three boss patterns to inspect quake
fissures, raised tempest bands and directed execution strands. Existing keys
and saved hotbar layouts are unchanged. See `docs/combat-release-effects.md`
and the projectile/hostile-contact checklist in `tests/manual-smoke.md`.

## Current sustained states and hostile charges (2026-11-05)

Launch `build-ninja-release/MediterraneanLauncher.exe` for play or use
`build-local/Debug/RPGNative.exe` in Visual Studio. The sustained-effects
revision is included in these rebuilt outputs.

Check Mage frost defence and Frost bloom, Scout snares/evasion, Warrior guard,
and all three boss warnings. Control effects now appear on practice dummies.
The live combat timers and current hotbar assignments are unchanged. See
`docs/sustained-spell-effects.md` and the matching section at the top of
`tests/manual-smoke.md` for reference comparisons and stress checks.

## Current textured combat effects (2026-11-05)

For this revision launch `build-ninja-release/MediterraneanLauncher.exe`;
Visual Studio debugging uses `build-local/Debug/RPGNative.exe`.
Both use the embedded effect atlas; no external image install is required.

Try Mage fire, frost, arcane and Thermal rupture, Warrior heavy/crossed cuts,
and Scout piercing/crossfire attacks. Inspect preparation at the hand,
projectile arrival, contact flash and the slower smoke/dust decay. Effects
fade at walls and terrain. Existing hotkeys, saved layouts and cooldowns are
unchanged by this material pass. See `docs/textured-combat-effects.md` and
the 2026-11-05 manual checks in `tests/manual-smoke.md`.

## Current spell and action-row revision (2026-11-04)

Use `build-ninja-release/MediterraneanLauncher.exe` for play or
`build-local/Debug` targets for Visual Studio debugging. Other build folders
are not certified to contain this revision; historical checkpoints below
refer to their own builds and save versions.

Right-click a hotbar icon to unbind it, or drag it into the world and release.
Drag from N to restore it. F5 saves customized rows. Existing layouts are
preserved: drag new skills from N to chosen keys. Fresh Warrior/Scout/Mage
layouts bind the new basic, link and finisher to Ctrl+1/2/3; their level gates
are 1/3/4. Alternate basics on one target within five seconds, optionally add
a link, then use a highlighted finisher. Missed/cancelled casts grant no chain.

Save version 23 reads versions 1-22; HOTBARS 8 reads versions 1-7.
See [spell revision and controls](docs/spell-chains-and-art.md).

## Current model integration and launch (2026-11-01)

Open `build-ninja-release/MediterraneanLauncher.exe` for normal play. The updated
player face, five additional human face identities and corrected authored NPC
heads are embedded in the game and used by world actors and interface portraits.
Existing characters and saves use them automatically; no Blender export or new
character is required.

Both Ninja configurations, `build-local/Debug`, `build-local/Release`, and the
`build-frontier-expansion/native` / `debug` copies are rebuilt with these assets.
The matching launcher always runs `RPGNative.exe` beside it. See
[model integration](docs/blender-assets.md) for the editable sources and checks.

## Latest gameplay checkpoint: populated frontier (2026-10-31)

Six new local commissions and six residents populate the current map, with 36 combat wolves/boars, twelve buildings, 105 trees and 186 authored prop placements. Start southwest at Darya (-27,-30) or southeast at Boris (29,-30), press E and accept the assignment. J > Local commissions lists and tracks this independent work. Existing profiles migrate automatically; a new character is not required. See [districts, rules and validation](docs/populated-frontier.md).

Use the rebuilt `build-local/Debug/RPGNative.exe` when debugging the Visual Studio solution, or `build-ninja-release/RPGNative.exe` for normal Release play. Their matching `MediterraneanLauncher.exe` launches the game beside it. The independently tested Release output is `build-frontier-expansion/native/RPGNative.exe`. Saves now write version 22 and read versions 1-21; older binaries cannot read the new files. Earlier checkpoint paragraphs below retain their original version numbers.

## Latest gameplay checkpoint: veteran encounters (2026-10-31)

Run `build-frontier-expansion/native/RPGNative.exe` for this validated output. After completing their original quests, revisit Radan, Ilar or Vesna with no active campaign assignment; press E and choose Begin rehearsal. Completed characters can now test the gate, vigil and Iron Court again. Use N for the revised Warrior sweep, Mage frost field and Scout piercing shot. No repeat rewards; health/potion/cooldown costs remain. Saving keeps the campaign; loading ends the transient replay. See `docs/veteran-rehearsals.md` for exact rules.

# Starting and Debugging Mediterranean

Current gameplay checkpoint (2026-10-31): the southern province includes the staged Iron Court assault and Warrior/Mage/Scout control/finisher combinations. The independent Release executable is `build-frontier-expansion/native/RPGNative.exe`; Debug output is `build-frontier-expansion/debug`. From the repository root, launch Release with `& .\build-frontier-expansion\native\RPGNative.exe`. Rebuild the normal launcher/game outputs with `./scripts/build-native.ps1 -Backend Ninja -Configuration Release` when using the launcher.

Use N to inspect/bind the level-6 control and level-10 finishing skills (fresh-profile defaults Ctrl+6/Ctrl+7). Vesna's final assignment requires defeating the sentries and breaking three seals with E before attacking the captain. A character that already completed that assignment keeps its completion; use an earlier character/save to play the revised quest. Current saves write version 21 and accept versions 1-20; older executables cannot read the new format. See [Iron Court and class combinations](docs/iron-court-and-class-combos.md) for mechanics, capture paths and verification limits.

Earlier checkpoints follow; their version numbers describe their original builds.

Setup/coat update (2026-10-25): fresh **8** casts the class setup attack; existing layouts can bind it from the seventh card in **N**. Compare moving Scout/Mage/Engineer preparation with planted heavy spells. In character creation, **Try next art** now cycles five attacks. Inspect cloth classes' coat panels while walking, reversing and jumping. Current saves write version 17 and read versions 1�16; use the rebuilt executable after saving. See [class openings](docs/class-openings.md), manual checks 238�239.

Signature/motion update (2026-10-25): current Visual Studio Debug and Ninja Debug/Release builds include six class arts. On a fresh layout, **7** casts the signature after basic attacks fill your class reserve. Existing layouts are kept: drag the sixth art from **N** to a slot. Signature and empowered heavy compete for that reserve. Character creation's **Try next art** cycles basic, heavy, technique and signature. Compare backward/sideways starts/stops, carrying posture, hair and boot detail. Saves now write version 16 (read versions 1�15); use the rebuilt executable after saving. Details: [class signatures](docs/class-signatures.md), manual checks 236�237.

Load-notification repair (2026-10-23): successful F9/character loads now clear inventory and merchant notices, including the inventory toast timer and its mouse blocker. After sorting/equipping, load immediately and check camera orbit over the former notice area. Failed loads retain the current session. See manual check 221.

Terrain performance check (2026-10-23): run `build-ninja-release/NavigationTests.exe --surface-benchmark` to compare the current surface-query workload. It also checks exact equivalence against the original calculation and writes no player saves. This measures CPU sampling cost rather than game FPS; walk over path/dock edges to check unchanged traction and footsteps.

HUD input repair (2026-10-23): the expedition tracker (including its waypoint row), sparring report and inventory notification now block mouse gestures through their visible panels. Camera orbit remains available in the world gaps after notifications expire. Journal quest titles fit their column. See manual check 220.

UI repairs (2026-10-23): weapon hover stats now include class damage bonuses, matching equipped attacks and the bag inspector. Long centered labels and item/spell tooltip titles fit their frames without overflowing. Check at 960x600 and your normal fullscreen size; manual check 219 covers comparisons and long labels.

Roster repair (2026-10-23): Save & choose character now keeps the hero you just played selected. Other classes remain available in their original slots. Successful F9 loads clear old menu save errors; F5 refreshes the menu's save result. See manual check 218.

Ground traction (2026-10-23): compare starts, reversals and releasing WASD on village paving, off-path meadow grass, dirt routes and the dock. Grass has a slightly longer stop; full running speed remains unchanged. Cross edges while steering and jumping. Air steering and targeted dash behavior retain their existing rules. See manual check 217.

Surface footsteps (2026-10-23): enable Effects and compare the village paving, southern dirt routes, off-path grass and western wooden dock. Walk, sprint, jump and dash across their boundaries. Stone should sound firm, grass soft, dirt grainy and timber hollow. AudioTests exports ground-contacts-preview.wav with one step/landing pair for each material, in that order. See manual check 216.

Return to character selection (2026-10-23): press Esc and choose **Save & choose character**. The current hero is saved before the roster opens; select another hero or choose Create character to use the existing class/appearance/name wizard. Release held keys/buttons before using the roster. If saving fails or another session changed the profile, the game stays open and explains the failure. F9 explicitly loads the external save; it discards unsaved local changes. Exit to desktop remains a separate button.

Regional ambience (2026-10-23): restart the rebuilt game and enable Effects. Walk from the village south into the meadow, then visit the astral anchor and northern bastion. Backgrounds should blend gradually; combat quiets them. Music can be muted to inspect ambience separately. AudioTests exports ambience-0.wav (wind), ambience-1.wav (village) and ambience-2.wav (astral). Check repeated loop boundaries, Effects mute and Alt-Tab; see manual check 214.

Adaptive music (2026-10-23): restart the rebuilt game, enable Music, then enter and leave combat. A restrained percussion layer fades in; it holds three seconds after danger passes and fades back out. Effects volume does not control this layer. AudioTests exports adaptive-score-preview.wav for a 20-second transition audition. See manual check 213.

Spatial combat audio (2026-10-23): use headphones or stereo speakers with the rebuilt game. Orbit the camera around an attacking enemy and compare nearby versus distant spell impacts. Your own movement/release feedback stays centered. AudioTests exports spatial-combat-preview.wav into the build directory for left-to-right audition. Mono/surround devices receive distance attenuation with default channel routing; directional stereo is the implemented scope. See manual check 212.

Mystic chronicle audio (2026-10-22): restart the rebuilt game to generate the replacement soundtrack/effects bank. Esc exposes independent Music and Effects sliders. The full score is 48 seconds; listen through its quieter opening, horn/drum section and ending. AudioTests also exports dawnwatch-music.wav, effects-preview.wav and combat-mix-preview.wav into the build directory for audition without gameplay. See docs/sound-design.md and manual check 211.

Loading presentation (2026-10-22): start the rebuilt launcher/game to see the native title card during graphics initialization, followed by the hall-style preparation screens. Enter World presents a matching screen before the first world render. Stages can pass quickly; no minimum wait is imposed. Hidden startup/benchmark modes retain their existing flow. Manual check 210 covers visible startup, window behavior and the entry transition.

Character creation inspection (2026-10-22): select Create character, choose a calling and continue to Identity. Click any complexion, hair or tunic swatch directly; arrows still cycle choices. Face close-up smoothly frames the head/shoulders, Class action plays the selected class's heavy animation without combat, and Reset view restores orientation/full-figure inspection. These controls also work on readable roster previews. Creation still requires explicit confirmation and never replaces an occupied class slot. Manual check 209 covers live acceptance.

Movement/meadow (2026-10-22): launch `build-ninja-release/MediterraneanLauncher.exe`. Walk south from the village through the paved entrance onto the dirt fork near (0,-22); explore its western/eastern branches and inspect M for matching routes. Reverse WASD while running, slide along walls and jump while changing direction. Ground reversals have stronger tapered traction; airborne momentum is retained. See manual check 208. The new meadow treatment does not introduce slopes or jumping onto rocks.

Class clothing (2026-10-22): use `build-ninja-release/MediterraneanLauncher.exe`. Compare class previews, then C/I in the world. Chest, shoulder and belt equipment now controls class fittings; removing a slot removes its details. Try a different creation dye, jump and attack to inspect attachments. See docs/class-clothing.md and manual check 207. These are fitted details on the current body, not a replacement character model.

Navigation/quest repair (2026-10-22): Ninja Debug and Release now include faster route/line-of-sight checks for the larger island. After the western/northern battles, the completion message names Elian/Serevan correctly. Run manual check 206; for the isolated CPU workload run `build-ninja-release/NavigationTests.exe --benchmark`. This does not launch the game or write player saves. Timing evidence and limitations are in docs/graphics.md.

Class recovery update (2026-10-22): use the rebuilt Ninja Release launcher, take damage, then press **4** to compare each class's recovery shapes and sound family. Paladin/Priest/Mage/Psionic/Engineer gain 18/10/14/12/8 ward capacity respectively. N and spell tooltips show this benefit; the existing barrier display tracks remaining capacity. Full health rejects the cast, and wards never stack. No save-format change from version 13. See docs/class-combat-effects.md and manual check 205.

Frontier expansion (2026-10-22): launch `build-ninja-release/MediterraneanLauncher.exe`. M shows the enlarged 58 × 62 m island; J lists twelve assignments. After the keeper's seven dispatches, visit **Warden Elian west of the dock → Surveyor Mara east of the training ground → Archivist Serevan beyond the old anchor**. E speaks to residents and reads the three coastal survey stones; each assignment requires explicit acceptance and hand-in. The level cap remains 10. F5 writes version 13, retaining survey notes; versions 1–12 remain readable. Use the current executable after saving, because older builds cannot read version 13. See [frontier expansion](docs/frontier-expansion.md), manual checks 202–204 and current validation in progress.md. There are now 37 regression suites; Ninja outputs are current, while `build-local` remains from an earlier pass.

Class effects update (2026-10-22): use the rebuilt `build-ninja-release/MediterraneanLauncher.exe` (or its adjacent `RPGNative.exe`). Compare keys 1/2 across classes, fill the named reserve with landed basics, then use 2 again. Inspect the different projectiles/contacts and live barrier, root, snare, stun and exposure effects. Enable effects audio to compare releases and absorbed-hit cues. See [class combat effects](docs/class-combat-effects.md) and manual checks 199–201. There are now 36 regression suites. The existing Visual Studio `build-local` executable has not been refreshed by this pass; Ninja builds use the installed SysWOW64 command interpreter only in the build process because this tool session cannot start the default interpreter. No machine setting was changed.

Save/input repairs (2026-10-22): F5 rejects stale progress if another session changed or removed the selected save. F9 explicitly loads the current same-class file before later saves. Failed character creation keeps its editable draft and retry action. Ctrl/Alt shortcuts no longer insert letters into names; Caps Lock/Shift work together, and a word separator no longer resets the preview name. No save-format change in this repair.

Class equipment update (2026-10-22): rebuild normally, select a class and compare the world model with C/I and the roster. G swaps the existing starting/reward tiers. Scout uses a hand crossbow, Engineer a pistol, Paladin a mace, Demonologist a cleaver, Bard a baton and the casters use staffs/scepter/focus. Keys 1/2 require the Scout/Engineer weapon to be equipped. Use Release for animation/audio acceptance and manual checks 183–185. `ClassEquipmentTests` adds equipment, migration/trade, shot timing, fitted-grip and GPU-view coverage; there are now 34 regression suites. No save conversion is needed.

Character creation update (2026-10-22): after Play, follow **Create character → choose a class → Appearance & name → Create character → Enter World**. Review the class's four abilities and three talent branches, then enter a name and choose complexion, hair color and tunic dye. Confirming creation writes the profile; Cancel writes nothing. Saved heroes remain separate from creation. Each class has its own save and N-key build. Complete the patrol and anchor quests, then return to the keeper for seven more assignments through level 10. The launcher, roster, panels and atlas use the updated aged fantasy artwork. See [class controls, slots and progression](docs/classes-and-campaign.md); manual checks 177–180 cover the expansion.

This guide covers the native C++17 / DirectX 11 game on Windows.

Launcher update (2026-10-21): use `.\scripts\build-native.ps1 -Backend Ninja -Configuration Release -Test -Launcher`, or open `MediterraneanLauncher.exe` next to the built game. Select fullscreen/windowed mode and a window size, then Play. In the game, review the current character's nickname, level, class and equipped preview, then select Enter World. The saved character is offered automatically; a missing save offers the level-1 starter. Direct RPGNative/F5 launches use the same selection screen. Preferences stay beside the launcher; gameplay saves remain in `saves/`. The Visual Studio output is `build-local/Debug/MediterraneanLauncher.exe`. Keep RPGNative as the startup project when debugging the game itself. See [the launcher guide](docs/launcher.md) and manual checks 174–175.

Static asset update (2026-10-21): edit `assets/weapons/frontier-blade.obj`, then build normally to validate and embed the mesh. CMake runs `MeshAssetCompiler` automatically before compiling geometry; no runtime OBJ file or model editor is required. Invalid exports report a source line and stop the build while retaining the previous header/executable. Fix the source and obtain a successful build before pressing F5. See [Asset authoring](docs/asset-authoring.md) for the coordinate/export contract and manual check 173 for the playtest loop.

Continuous-hand/startup update (2026-10-21): Visual Studio Debug is rebuilt for F5. Inspect bare/gloved hands in C, then attack/jump and cast Mend with/without a shield. Palms and fingers now share a continuous skinned surface; distant hands simplify with their owner. Use Release and manual checks 170–171 for appearance and frame pacing. All 26 suites and Visual Studio spawn/combat/veteran checks pass; measurements/logs are in `build-hand-skin/` and `docs/graphics.md`.

Shaders now compile during the native build through the SceneShaderCompiler target. The first build after changing `engine/SceneShader.h` takes longer, but the game uses embedded bytecode on launch. Continue to build through the existing script/CMake solution; do not edit `generated/<configuration>/SceneBytecode.generated.h`. If shader compilation fails, fix the reported shader source and rebuild before launching. Debug and Release have separate generated files. To compare the embedded bytes against independent compilation, run `.\scripts\check-scene-shader.ps1 -GeneratedHeader .\build-ninja-debug\generated\Debug\SceneBytecode.generated.h`.

Character distance-detail update (2026-10-21): Visual Studio Debug is rebuilt for F5. Use Release and F3 while approaching/leaving NPCs and enemies: the body counts now have a second `Parts` line for simplified/omitted attachments. These count queued world parts, including offscreen shadow casters, and exclude portraits. Nearby characters and C portraits retain full heads/equipment; distant parts simplify with the same decision as their body. Resize/F11, orbit, change equipment and inspect shadows using manual checks 168–169. Logs: `attachment-lod-validation.log` in both Ninja directories, Debug `attachment-lod-final-{build,test}.log`, `build-local/attachment-lod-build.log` and three `attachment-lod-*.png.log` runtime reports. Performance measurements and their limits are in `docs/graphics.md`.

Hand/grip update (2026-10-21): Visual Studio Debug is rebuilt for F5. Inspect C with/without gloves, sword and shield. Use Strike/Heavy while moving/jumping and check that the fist, blade and guard stay aligned. Unequip the shield, take damage and cast Mend to see the left palm turn and open; with a shield the grip remains closed. Manual checks 166–167 cover live transitions. All 24 suites pass in Debug/Release, with focused hand reruns after the final thumb correction. Logs are `hands-validation.log` and `hands-final-test.log` in each Ninja directory, `build-local/hands-build.log` and three `hands-*.png.log` runtime reports. Twelve hand diagnostic images are in each Ninja directory; measurements are in `docs/graphics.md`.

Face and attention update (2026-10-21): Visual Studio Debug is rebuilt for F5. Inspect the face in C (unequip the helm to see the brows), wait for a blink, then select a nearby enemy with Tab and turn slightly away with RMB. The head/eyes should ease toward the target without changing weapon aim. Approach the keeper/quartermaster and open their interaction; compare focus, hurt and welcome expressions. Use Release for visual/performance acceptance and manual checks 163–165. All 23 suites pass in both configurations; logs are `face-validation.log` in each Ninja directory, `build-face/shaders.log`, `build-local/face-build.log` and the three `face-*.png.log` runtime reports. Twelve `face-*.png` diagnostic views are in both Ninja build directories.

Character LOD/performance (2026-10-21): the Visual Studio Debug executable is rebuilt for F5. In Release, press F3 and move/orbit between nearby and distant characters: the new body-detail line reports queued near/mid/far bodies from the previous frame, including offscreen shadow casters and excluding portraits. C always uses the full-detail body. Selection follows screen size, so fullscreen/resolution changes can promote detail without moving the camera. Manual checks 161–162 cover transitions, shadows, portrait isolation and sustained play. All 22 suites pass in both configurations; logs are `body-lod-validation.log` in each Ninja directory and `build-local/body-lod-build.log`, with spawn/combat/veteran `body-lod-*.png.log` runtime results. See `docs/graphics.md` for the paired Release measurements and memory tradeoff.

Character bug fixes (2026-10-21): the rebuilt Debug executable includes smooth release of a landing crouch when jumping again, contact-timed landing clips and stable limb skin rotation through attacks. Use manual checks 159–160 in Release: chain jumps soon after landing, then Strike/Heavy while airborne or during Mend recovery. Logs: `character-bugs-validation.log` in both Ninja directories, `build-local/character-bugs-build.log` and the three `character-bugs-*.png.log` runtime reports.

Skinned characters and movement clips (2026-10-21): Visual Studio Debug is rebuilt for F5. Inspect the connected body in C, then test forward/back/side movement with RMB, starts/stops, turning, Space jumps, landing and combat. Eleven motion clips blend over the existing responsive simulation; equipment and shadows follow the same rig. Use Release for performance/feel, and manual checks 157–158 for acceptance. All 22 Debug/Release suites and Visual Studio spawn/combat/veteran runtime checks pass. Evidence: `skin-clips-final.log` in both Ninja directories, `build-local/skin-clips-build.log` and `build-local/skin-clips-*.png.log`. Geometry/memory costs and remaining art/physics limits are in `docs/graphics.md`.

Animation bug fixes (2026-10-21): Visual Studio Debug is rebuilt for F5. This build fixes delayed hit recoil, enemy tint duration and sword snapping across attack/movement transitions. Run manual check 156 in Release for live combat/jump acceptance. All 21 Debug/Release suites and the Visual Studio spawn/combat/veteran startup/render checks pass. Logs: `animation-contact-validation.log` in each Ninja directory and `build-local/animation-contact-build.log` with the matching runtime PNG logs.

Combat bug fixes (2026-10-20): rebuild to get correct enemy contact order and within-frame effect/recovery timing. Visual Studio Debug is rebuilt for F5; use Release to judge combat feel. Manual check 155 covers enemy warnings, hits, misses, interruption and defeat. Automated evidence: `combat-timing-bugs-validation.log` in both Ninja build directories, `enemy-contact-before.log` for the original failure, and `build-local/combat-timing-bugs-build.log` plus spawn/combat/veteran runtime logs.

Performance update (2026-10-20): static scenery is cached and hidden sky pixels skip cloud shading. Use a **Release** build for performance testing: `.\scripts\build-native.ps1 -Backend Ninja -Configuration Release -Run`. For repeatable hidden workloads run `.\scripts\build-native.ps1 -Backend Ninja -Configuration Release -BenchmarkSuite`; the report now separates CPU update, scene/HUD preparation and final submission/present costs. The rebuilt Visual Studio Debug executable is ready for F5 debugging. Manual check 154 covers live visual/gameplay acceptance; `docs/graphics.md` records paired measurements and 92 pixel-identical captures.

Input bug fixes (2026-10-20): rebuild to get reliable cancellation of build confirmations and inventory drags across Alt-Tab, native window movement/resize and system menus, including when RMB is not held. Interrupted clicks/shortcuts and queued scroll must not replay after returning. Release held buttons and press again to start a fresh gesture. Run manual check 153; automated evidence is `input-bugs-validation.log` in both Ninja directories and `build-local/input-bugs-build.log`.

Build/loadout update (2026-10-20): rebuild, press **N**, then **Saved builds**. Select one of three slots, preview a specialization preset or **Preview my active build**, inspect the stat comparison, then **Store in loadout** and confirm. **Apply preview** also requires confirmation and an alive, grounded champion outside combat/actions. Changing builds cannot heal or reset active cooldowns. Press **F5** to persist the active build and all slots; **F9** restores them. Version 10 migrates versions 1–9 with three empty slots and preserves existing talents. New champions may inspect level-three presets but must earn both points to use them. **Talents & spellbook** returns to the nine-node tree and four spell cards. Manual checks 147–152 cover the complete flow. Automated reports are `loadout-validation.log` in both Ninja directories and `build-local/loadout-build.log`.

Motion/equipment follow-up (2026-10-20): rebuild, then test a running Space jump from several points in the stride, RMB side steps, reversals and landings. Look for continuous feet, weight transfer and the folded cloak settling after movement. Open C/I to inspect the alcove, combat-stat tiles, leather bag cells and item cards. Run manual checks 143–145. Build/test logs for this pass are `build-ninja-debug/motion-interface-pass.log`, `build-ninja-release/motion-interface-pass.log` and `build-local/motion-interface-build.log`.

Startup crash recovery (2026-10-19): the access violation in `std::exchange` at `0x43340008` came from incompatible old/new game libraries after a shader compile failure. The shader now builds, and `build-local/Debug/RPGNative.exe` has been rebuilt and passed a hidden startup/render check. Stop the previous debug session and press F5 with RPGNative selected. If any future build fails, cancel launching the older executable; fix the first compiler error, then use **Build > Rebuild Solution** before debugging. Do not edit MSVC's standard-library headers or disable access-violation reporting.

Post-merge quest build errors (C3516/C1903 and unresolved quest functions) are fixed in `quests/QuestText.h.in`; CMake regenerates the header automatically. The actual Visual Studio Debug executable has been rebuilt. Stop any older debug session and press F5 with RPGNative selected. Do not edit `QuestText.generated.h` directly.

Current validation (2026-10-20): twenty native suites pass in Ninja Debug and Release, and the Visual Studio Debug executable rebuilds. Runtime captures from this pass are `build-local/video-pass-*.png`; test diagnostics include `effects-combat-hud.png` and the scaled `quest-dialogue-*.png` files in each Ninja build directory. Historical logs below describe earlier revisions. Interactive feel and listening remain manual acceptance.

To inspect this pass: stop an older run, start `build-local/Debug/RPGNative.exe` or use F5 with RPGNative selected, approach a raider and press Tab then 1/2. Watch the wind-up, contact and recovery meter: damage and impact sound must occur at contact. Use RMB with W/A/S/D to compare forward, sideways and backward strides; release movement during a jump to retain flight momentum. C/I move the unit frames out of the way; E at the keeper shows the parchment dialogue. See checks 139-142 in tests/manual-smoke.md.

Jump physics: run, jump, release movement and observe landing. Momentum should continue through flight, with ground braking starting at contact. Takeoff no longer gets an extra frame of ground acceleration, and landing frames count only grounded walking distance for gait/audio. Manual check 98 covers live feel; `landing-physics-validation.log` records automated checks in each Ninja build directory.

Audio: launch the visible game for music and gameplay sounds. Escape provides separate Music/Effects +/- controls; 0 mutes a channel. Initial levels are 35% music and 70% effects, retained only during the session. Alt-Tab/minimize suspends playback. If no audio device can initialize, the menu shows "Audio unavailable" and gameplay continues; restart after changing a failed output device. Hidden smoke/benchmark runs stay silent. `AudioTests` writes `dawnwatch-music.wav` and `effects-preview.wav` and runs a muted device check; logs are `audio-validation.log` in each Ninja directory. Manual checks 93–95 cover listening and lifecycle behavior.

Cursor: rebuild and launch to see the emerald/gold native pointer inside the game. The click hotspot is its tip; normal window-border cursors remain available. `cursor-validation.log` records automated checks, and `cursor-preview.bmp` is an enlarged diagnostic in each build directory. Native cursors are absent from GPU smoke PNGs. See manual check 92 for live/mixed-DPI behavior.

Interface pass: open I/C and hover bag or equipment cells, then hover Buy in the quartermaster panel. Cards show stats, colored differences from worn gear, counts/value and current action availability. `InterfaceTests` writes six `tooltip-bag-*.png` / `tooltip-shop-*.png` diagnostics at three resolutions; logs are `item-tooltip-validation.log` in each Ninja directory. See manual check 91.

Physics pass: walk/sprint diagonally into a wall, trace building corners, and dash toward trees/the island boundary. The actor should reach contact and slide without crossing solids or favoring one axis. `NavigationTests` covers swept collision; full logs are `swept-physics-validation.log` in both Ninja directories. See manual check 90. This is flat-map character collision, not a rigid-body or terrain-slope system.

Latest bug-fix logs are `trail-history-validation.log` in both Ninja directories. `CombatEffectsTests` adds `effects-history-60.png`, `effects-history-144.png` and `effects-history-1000.png` to check blade history at high update rates. Manual check 89 covers the same issue during play.

Latest CPU optimization logs: `transform-validation.log` in each Ninja build directory. Release `transform-before-*.txt` / `transform-after-*.txt` contain the three-run workload comparison, and `transform-image-comparison.txt` records pixel differences. Manual check 88 covers live performance acceptance.

Shadow filtering: inspect boot contacts, thin posts and the village buildings while moving/orbiting slowly. Cubic weights sharpen nearby shadow detail without increasing the sixteen-comparison filter or texture memory. Manual check 87 includes the near/far transition. Validation logs are `shadow-cubic-validation.log` in each Ninja directory; Release reports compare the old filter (`shadow-cubic-before.txt`) with the new filter (`Release-benchmark-suite.txt`).

Camera smoothness: scroll in/out and reverse while zooming, then move past a wall or tree. Zoom and camera recovery should accelerate gently, while collision still retracts immediately. Manual check 86 covers this pass; its build/test logs are `camera-smoothness-validation.log` in each Ninja directory.

To inspect recovery effects, take damage, retreat to safety, then press 4 for Mend or Q for a potion. Mend produces green ascending ribbons; potions produce a smaller gold pulse. Both fade within 0.8 seconds at the activation position. Full-health/cooldown input must produce neither duplicate effects nor extra consumption. Manual checks 84–85 cover this pass. Latest combined logs are `recovery-validation.log` in each Ninja build directory; new diagnostics include `effects-mend-gameplay.png`, `effects-potion-gameplay.png` and three update-rate views per effect.

**Validation status (2026-10-21):** All 26 regression suites pass in final Debug and Release. Twelve shader entries compile without diagnostics and match the embedded build output byte for byte. The Visual Studio Debug executable passes hidden spawn/combat/veteran scenarios. Hand checks cover connected topology, deformation, mirrored grips/casting, external shadows, full GPU palette capacity, submission order, overflow and recovery; the existing distance/portrait/animation/interface suites also pass. Representative captures were inspected. Complete interactive and extended-session acceptance remains pending; see [progress.md](progress.md).

To build and play the latest version from PowerShell in `D:\Mediterranean`:

```powershell
.\scripts\build-native.ps1 -Backend Ninja -Configuration Debug -Test -Run
```

The verified output is `D:\Mediterranean\build-ninja-debug\RPGNative.exe`. The script locates Visual Studio and prepares its x64 compiler environment in a child process. It neither installs tools nor changes machine settings. This backend also works when MSBuild's per-user Windows SDK lookup is inaccessible.

## Quick recovery: Visual Studio cannot launch the startup project

Compiler debug records now use `/Z7` in Debug and RelWithDebInfo builds to avoid dependence on the shared MSVC program-database server (which failed with C1902 in this environment). Linking still produces `RPGNative.pdb` for source-level debugging. These are project-local CMake options; no installed toolchain or machine settings are modified.

To inspect the new planted-foot movement, walk/sprint over the village paving with F2, stop, reverse, turn, jump and dash. Watch supporting boots against paving joints; they should stay fixed until lifted. Repeat while a raider approaches and stops for its warning cone. Manual checks 81–83 cover these paths. `FootPlacementTests` runs through `-Test` and writes twelve `feet-*.png` diagnostics, including `feet-live-walk.png`, `feet-live-turn.png`, `feet-live-enemy.png` and `feet-live-combat.png`, separate from the 132 smoke views and 39 effect images. Current combined validation logs are `foot-placement-validation.log` in each Ninja directory. Release cost reports are `foot-placement-baseline-benchmark.txt` and `foot-placement-final-benchmark.txt`.

The latest movement pass is included in both Ninja executables. To inspect it, walk/sprint, reverse direction, release movement, jump, orbit/zoom and let an enemy approach. Expect a short braking step on release and retained momentum in flight; the camera should pull in immediately for obstacles and ease back out. `MotionTests` checks acceleration at 30/60/144 Hz and reset/combat/input behavior. Use manual checks 47–49 and 97 for physical input and visual acceptance.

The smoothing bug-fix follow-up adds checks 50–52: hold W while orbiting, cancel/reopen panels mid-orbit, skim an obstacle with the camera and pull an enemy close behind a trunk. `MotionTests` now also compares jump apex, constant-speed gait and camera clearance recovery across update rates. The camera holds briefly at obstruction edges before recovering, while inward zoom remains available.

If the green Start button shows `RPGNative.sln`, open that file as a solution instead of trying to launch it from Folder View:

1. Dismiss the error dialog. Clear the Solution Explorer search field using its **X** button; this field only filters the tree and does not select a startup target.
2. Choose **File > Open > Project/Solution** (**Файл > Открыть > Проект или решение**) and open `D:\Mediterranean\build-local\RPGNative.sln`.
3. In Solution Explorer, right-click the **RPGNative** C++ project under the solution and choose **Set as Startup Project** (**Назначить запускаемым проектом**).
4. Select **Debug** and **x64**, then press **F5**. The Start button should now show the local Windows debugger rather than the `.sln` filename.

This uses the solution already generated by the build helper. No manual compiler or linker paths are needed. If `build-local/RPGNative.sln` is missing in a fresh checkout, generate it using section 3 below.

To play the latest verified build immediately without Visual Studio, open `D:\Mediterranean\build-ninja-debug\RPGNative.exe` in Windows Explorer. This launches the last compiled version without a debugger; rebuild after source changes. The generated solution uses its own `build-local/Debug` output, so rebuild it in Visual Studio before testing new source there.

## 1. Required tools

Use Visual Studio 2022 with these components:

- Desktop development with C++ workload.
- MSVC x64/x86 build tools.
- Windows SDK.
- C++ CMake tools for Windows.

Visual Studio itself being installed does not guarantee that these components are present. Check them in Visual Studio Installer under **Modify**. The project build script does not install or download anything.

## 2. Recommended: open the project folder in Visual Studio

1. Start Visual Studio.
2. Choose **File > Open > Folder** and select `D:\Mediterranean`.
3. Let Visual Studio configure the root `CMakeLists.txt`. Watch the **Output** window for configuration errors.
4. Select an **x64 Debug** configuration. Its exact displayed name depends on Visual Studio's CMake configuration.
5. Select **RPGNative.exe** as the startup target in the toolbar. Do not select `SimulationTests` unless you intend to run the tests.
6. Press **F5** to build and start with the debugger, or **Ctrl+F5** to start without the debugger.

You do not need to create a new Visual Studio project or supply a `.sln` file. If configuration fails, resolve the first CMake error before attempting to launch.

## 3. Alternative: generate and open a solution

Open PowerShell and run:

```powershell
cd D:\Mediterranean
.\scripts\build-native.ps1 -Configuration Debug -Test
```

The script configures an x64 Visual Studio 2022 build, compiles it, and runs the simulation tests. It searches for CMake on PATH and then in the Visual Studio installation.

After successful configuration/build:

1. Open `D:\Mediterranean\build-local\RPGNative.sln` in Visual Studio.
2. Select **Debug** and **x64**.
3. In Solution Explorer, right-click **RPGNative** and select **Set as Startup Project**.
4. Press **F5**.

The generated solution belongs to the build directory. Edit the root `CMakeLists.txt` when changing the project structure; generated project files can be overwritten by CMake.

Visual Studio's Open Folder workflow uses its own output directory. The helper's default `VisualStudio` backend uses `build-local`; `-Backend Ninja` uses `build-ninja-debug` or `build-ninja-release`. Do not mix generators in one build directory.

## 4. Build, test, or launch from PowerShell

Run these commands from `D:\Mediterranean`:

| Task | Command |
| --- | --- |
| Build, test, and play using Ninja/MSVC | `.\scripts\build-native.ps1 -Backend Ninja -Configuration Debug -Test -Run` |
| Validate Ninja Release, including rendered captures | `.\scripts\build-native.ps1 -Backend Ninja -Configuration Release -Test -SmokeTest` |
| Measure Release rendering and memory | `.\scripts\build-native.ps1 -Backend Ninja -Configuration Release -Benchmark` |
| Profile walking, combat and the merchant interface | `.\scripts\build-native.ps1 -Backend Ninja -Configuration Release -BenchmarkSuite` |
| Launch the verified Ninja Debug build | `.\build-ninja-debug\RPGNative.exe` |
| Build Debug | `.\scripts\build-native.ps1 -Configuration Debug` |
| Build Debug and run regression tests | `.\scripts\build-native.ps1 -Configuration Debug -Test` |
| Build, test, and launch Debug | `.\scripts\build-native.ps1 -Configuration Debug -Test -Run` |
| Build, test, and launch Release | `.\scripts\build-native.ps1 -Configuration Release -Test -Run` |
| Build, test, and capture a hidden render smoke test | `.\scripts\build-native.ps1 -Configuration Debug -Test -SmokeTest` |
| Launch an existing Debug build | `.\build-local\Debug\RPGNative.exe` |
| Launch an existing Release build | `.\build-local\Release\RPGNative.exe` |

`-Run` starts the game without attaching the Visual Studio debugger. Launching an existing executable does not rebuild changed source files. Use Debug for breakpoints and inspecting variables; use Release for later performance checks.

`-SmokeTest` captures spawn, combat windup, captain windup, and a veteran after both quests. Each scene is captured at 960x600, 1600x900, and 1280x720 in the selected build directory. For example, `build-ninja-debug/Debug-combat.png` is the 1280x720 frame and `Debug-combat-960x600.png` is the smaller variant. Each scenario also creates `-overview.png` and `-character.png` without the HUD, plus `-menu`, `-inventory`, `-equipment`, `-atlas`, `-journal` and combined `-equipment-bag` at all three sizes. The veteran adds `-base-outfit`, `-travel-outfit`, `-sparring`, `-sparring-interface`, `-watchman-character` and `-equipped-sparring` at 1280x720, plus `-quartermaster`, `-purchased-equipment` and `-buyback` at all three sizes. Eight further 1280x720 views inspect the character: `-pose-front`, `-pose-profile`, `-pose-back`, `-pose-walk-left`, `-pose-walk-right`, `-pose-strike-start`, `-pose-strike-mid` and `-pose-strike-end`. Total: 132 smoke captures per configuration, including six animation layers and four live jump stages described below. The test also verifies hidden fullscreen size and windowed restoration. The adjacent `.png.log` records the result. `-Test` runs all 34 registered suites, including class actions/campaigns, character selection, launcher, asset compilation, skinning, hands, movement, effects, input and persistent gameplay. InterfaceTests also writes `inventory-drag.png` in the build directory.

For a specific render fixture: `RPGNative.exe --smoke-test <absolute-output.png> <absolute-snapshot.save>`. This optional snapshot is validated in memory and never replaces `saves/patrol.save`. Provided fixtures are under `tests/fixtures`. Captures do not replace interactive playtesting. See [graphics and measured budgets](docs/graphics.md) for the generated art, memory limits and benchmark methodology. `-Benchmark` writes `<Configuration>-benchmark.txt`; it runs a hidden stationary scene and does not measure interactive FPS.

The veteran also adds seven environment views: `-environment-overview`, `-environment-canopy`, `-environment-training`, `-environment-dock`, `-environment-village`, `-environment-stall` and `-environment-ruin`. These are part of the 132-capture total. To inspect in game, follow the paved street from the spawn plaza and the dirt branches to the dock, training post and northern anchor; M shows those same routes and building roof colors. Use F2 and mouse orbit to inspect vegetation, house details, the supply canopy and the filled ruin gateway. The gameplay floor remains flat and building interiors remain inaccessible.

`-BenchmarkSuite` writes `<Configuration>-benchmark-suite.txt` in the selected build directory. It runs four hidden 1280x720 workloads: stationary HUD, village walking with an orbiting camera, repeated combat with camera movement, and the merchant with character/bag windows. Each uses 90 warmup and 600 measured frames with a fixed 1/60-second simulation step and presentation interval 0. It reports CPU median/p95/max, asynchronous GPU observations, peak submissions/triangles and resource bytes. Walk distance and combat hits verify the workloads actually ran. Setup and in-memory snapshot loads are excluded; player saves are never written. For an existing executable use `RPGNative.exe --benchmark-suite <absolute-report.txt>`. This is a short scripted workload test; use F3 and the manual checklist for visible-gameplay, input and long-session checks.

The earlier CPU optimization comparison uses three runs of each build, alternating baseline/optimized order. Saved reports are `build-ninja-release/performance-baseline-run1.txt` through `run3.txt` and `performance-optimized-run1.txt` through `run3.txt`; interpretation and resource totals are in [graphics.md](docs/graphics.md). `performance-image-comparison.csv` records exact matches for all 132 saved Release captures. Rebuilding or running a benchmark does not change the application settings or player saves. Use manual check 68 for actual fullscreen/input performance; hidden timing includes submission/presentation and should not be converted directly into gameplay FPS.

The 2026-10-22 renderer optimization shares cloud lighting through a 16 KiB field. Current paired reports and preserved baseline/optimized executables are in `build-perf-oct22/`; see [measured results and limits](docs/graphics.md#shared-cloud-lighting-2026-10-22). Median frame time improves in all four workloads, but walking p95 does not. Manual check 195 covers visible gameplay and portrait/fullscreen transitions.

For shadow regressions, run the normal `-Test` command or `ctest --test-dir build-ninja-debug -R ShadowTests --output-on-failure` from a terminal with CTest available. The hidden GPU test writes `shadow-*.png` diagnostic pairs in the build directory and compares actual pixels for contact, material changes, inclined surfaces, moving/offscreen casters, clearing, resize and portrait isolation. Focused-map checks cover thin-post retention, snapped-grid stability, the detail/distant overlap and distant fallback; CPU checks verify stable projection matrices. Queue regressions compare fully culled world/portrait batches against clean references and test a dense scene plus the 4,096/4,097-object capacity boundary. These diagnostics are separate from the 132 game smoke views. To inspect live shadows, rebuild/run Release, hide the HUD with F2, then orbit around boots, village steps, tree trunks, the stall and wall braces. Use manual checks 53–55 and 64–67; fullscreen motion and visual acceptance still require playing the game. Latest validation logs are `shadow-fixes-validation.log` in each Ninja build directory, and the saved Release cost report is `build-ninja-release/shadow-fixes-benchmark.txt`. Shadow storage remains 8 MiB after the queue fixes.

The animation pass adds veteran captures `-animation-idle-inhale`, `-animation-idle-exhale`, `-animation-jump-rise`, `-animation-jump-fall`, `-animation-landing` and `-animation-recoil`. Four further `-jump-rise`, `-jump-apex`, `-jump-fall` and `-jump-landing` images exercise the real jump simulation and its world shadows. All ten belong to the 132-image smoke total. To inspect live, rebuild/run the current executable, use F2, stand on clear paving and press Space; watch the legs extend before landing and the knees briefly compress. Stand near the keeper/quartermaster and open C to inspect restrained idle motion. Use sparring for nonlethal hit reactions. Manual checks 56–60 cover transitions, attachments, repeated hits, defeat-screen cleanup and reset paths; automated captures cannot establish how the animation feels during play. AnimationTests also checks exact landing timing at 30/60/144 Hz and uneven steps. The bug-fix validation logs are `animation-fixes-validation.log` in each Ninja build directory.

## 5. Debugging basics

For the latest surface/lighting pass, rebuild and run Release, hide the HUD with F2 and inspect the village paving, roof tiles, timber, plaster, clothing and armor. Walk/turn while watching fabric and wood grain: detail should follow the object. Open C, rotate the portrait, then inspect shadows near wall braces and steps. Orbit/pitch the camera to check that clouds follow the view direction and remain distant during walking. Manual checks 70–73 cover relief, highlights, movement, sky and performance. `graphics-bugs-validation.log` in each Ninja build directory records final tests/captures; `build-ninja-release/graphics-bugs-benchmark.txt` contains final workload timings. The earlier paired surface-cost reports are `realism-baseline-benchmark.txt` and `realism-final-benchmark.txt`; earlier screenshots are retained under `build-ninja-release/realism-baseline-captures` for comparison.

For combat effects, rebuild/run Release, select a nearby raider with Tab, and use 1 for the gold Strike crescent or 2 during a windup for the larger cyan/violet Heavy Strike and interrupt burst. Watch for a bright contact core, expanding ring, tapered sparks and fading motes. After completing the campaign, E at the eastern training post provides repeatable nonlethal practice. F2 makes the effects easier to inspect; C/I and Esc exercise panel transitions. Manual checks 74–80 cover trails, hits/misses, camera angles, scenery occlusion, lifecycle and performance. `CombatEffectsTests` is included in `-Test` and creates 39 `effects-*.png` diagnostics, including `effects-heavy-gameplay.png`, `effects-heavy-front.png`, `effects-heavy-opposite.png`, `effects-heavy-afterglow.png`, `effects-enemy-hit.png` and `effects-heavy-equipment.png`; these are additional to the 132 smoke views. Current validation logs are `cinematic-effects-validation.log` in each Ninja directory. Release reports `cinematic-effects-baseline-benchmark.txt` and `cinematic-effects-final-benchmark.txt` compare the initial and enhanced effects, including effect frames/vertices. Tests do not write player saves.

For the latest smoothness pass, use manual checks 61–63. On open ground, alternate short WASD taps, sustained movement and Shift, then reverse direction and release the keys. Character motion should settle without physical drift. Use sparring to compare walking into a windup and strike recovery; the displayed attack cone must stay authoritative. MotionTests covers smooth starts/stops, rapid retargeting, reset velocities, bounded channels and update-rate agreement. Latest validation logs: `smoothness-validation.log` in each Ninja build directory.

With the Visual Studio editor focused:

| Shortcut | Action |
| --- | --- |
| F9 | Toggle a breakpoint on the selected executable source line |
| F5 | Start debugging or continue after a breakpoint |
| F10 | Step over the next statement |
| F11 | Step into a function |
| Shift+F11 | Step out of the current function |
| Shift+F5 | Stop debugging |

Useful breakpoint locations:

- `main.cpp`, inside `wWinMain`: application entry and initialization failure.
- `engine/Engine.cpp`, inside `Engine::Tick`: frame update and rendering sequence.
- `engine/Renderer.cpp`, inside `Renderer::Check`: failed DirectX calls. A conditional breakpoint on `result < 0` avoids stopping on successful calls.
- `game/Simulation.cpp`, inside `Simulation::UseAbility`: target, range, damage, and cooldown behavior.
- `game/Simulation.cpp`, inside `Simulation::Interact`: quest and reward transitions.
- `game/Simulation.cpp`, inside `Simulation::Load`: save validation.
- `game/Inventory.cpp`, inside `Inventory::Apply`: bag swaps, equipment compatibility and stale-drag rejection.
- `game/Trade.cpp`, inside `Simulation::PurchaseStatus` / `Buy`: range, quest, stock, capacity and gold checks.
- `game/Progression.cpp`, inside `Simulation::StartSparring` / `EndSparring`: practice lifecycle and results.

When execution pauses, inspect **Locals**, **Watch**, and **Call Stack** under **Debug > Windows**. The **Output** window's Debug output contains shader compiler messages and renderer diagnostics. Use Build output for compiler/linker errors.

For an exception, inspect the call stack and the first relevant project frame before continuing. If a breakpoint is hollow or never hits, confirm that you built Debug, launched the matching executable, and are using its matching symbols. Stop the game before rebuilding if the linker reports that the executable is in use.

**F5 and F9 depend on focus:** in Visual Studio they control debugging and breakpoints; with the game window focused they save and load game progress. The game also suspends simulation while it is unfocused or minimized.

## 6. First gameplay test

This walkthrough uses Warrior for its health/damage examples. Other classes follow the same quests with their own stats and ability names. After the anchor, collect the remaining raider bags and return to the keeper for the seven frontier dispatches through level 10.

Gameplay opens in borderless fullscreen by default. The launcher can select windowed mode and an initial size, fitted to the desktop work area. Use F11 or the Display button in the Escape menu to toggle modes. This changes only the game window. The intended scene is a floating island with an outpost, blue player, red raiders, and gold quest beacon. A blank window is no longer the expected result.

1. Press **E** near the dressed keeper beneath the gold marker at spawn to accept the patrol. Existing text calls him the beacon keeper.
2. Follow the path north with **WASD**. Hold **Shift** to sprint and press **Space** to jump.
3. Hold the **right mouse button** and drag to orbit; use the **mouse wheel** to zoom.
4. Press **Tab** to select a raider, move into melee range, and use **1** for strike or **2** for heavy strike.
5. Use **3** for a melee charge or ranged backward escape and **4** to heal after taking damage. Land basic hits to fill the class reserve, then use **2** for its empowered effect. Scout/Priest/Mage/Necromancer/Psionic/Engineer heavy preparation requires standing still; N explains the kit. See [combat disciplines](docs/class-combat.md).
6. Defeat a raider and press **E** near its bag to collect 5 gold and one healing potion.
7. Return to the beacon and press **E** for 25 gold and the watchguard blade. Press **G** to equip it and increase melee damage.
8. The patrol reward also grants 60 XP; together with one kill this earns level 2 and 120 maximum health. Press **E** again to accept **Secure the Astral Anchor**.
9. Defeat the remaining raider and the violet captain. Orange cones announce attacks: move outside them, dash away, or press **2** to interrupt a windup. The captain has a longer windup and hits harder.
10. Approach the violet crystal in front of the northern ruin, press **E**, and stand still for three seconds. Movement and actions cancel stabilization. Return for 50 gold, 120 XP, ward armor, and level 3.
11. Press **C then I**. Drag the tunic from the bag onto Chest to swap armor; drag gear back to a bag cell to remove it. Right-click also equips/removes/drinks. Use Sort to compact the bag. Attributes and both character views follow the worn items; ward armor reduces damage only while equipped.
12. Follow the cyan map marker to the eastern training post at `(12, -2)`. Within 2.5 units, press **E** to start a 30-second sparring round. The 180-HP guard uses telegraphed melee attacks; **2** interrupts. Compare damage with ward armor and the tunic. **E** stops, leaving the area ends the round, and reaching 1 HP ends it nonlethally. No XP/loot is awarded and no health, cooldowns or potions are refunded. A damage report appears when the round ends.
13. Visit the orange quartermaster marker at `(3, -12)`, near the village entrance. Stand within 2.75 units and press **E**. The shop opens beside the bag; **C** adds the character window. Buy the helm for 20 gold and shield for 35, then right-click or drag each into **Head / Off hand**. Gear unlocks after the patrol hand-in. Bought gear starts in the bag; no item equips automatically. Use the portrait arrows and **Front** to inspect it.
14. With both quests completed and all three loot bags claimed, 90 gold becomes 35 after buying both pieces. Both rows become sold out. The fully equipped ward/helm/shield outfit shows 5 armor; a normal sparring hit now deals 3 instead of 8. Save/load and verify the same gold, stock and exact item locations. The vendor also stocks six draughts at 6 gold each. Retail stock resets only with a new expedition.
15. Select a potion stack with at least two items in the bag and press **Split half**. Half (rounded down) moves to a free cell. Select the second stack and use it while injured; only that stack should shrink. Drag the stacks together or Sort to merge them. Splits preserve the total number of potions.
16. While trading, select an unused bag item and click **Sell one** at the displayed price. Worn gear shows **Unequip to sell**. Selling a shield gives 17 gold; click its **Buyback** icon to reclaim it for 17. It returns to the bag and its retail stock stays depleted. Buyback survives closing the shop, saving/loading and death recovery. Spending the proceeds may make reclaiming unaffordable until you sell something else. R clears the whole expedition, including buyback.

Additional controls:

Mastery update (2026-10-23): **N → Mastery** opens nine additional talents per class, unlocked along three paths at levels 5, 7 and 9. **Plan a build → Add/Remove → Review draft** lets you compare and confirm custom builds. **Clear draft** does not reset live talents. Basic/heavy inputs pressed in the final 220 ms of recovery/cooldown can queue once; **NEXT** identifies the queued slot. Saves now use version 14 and migrate versions 1–13. Use the rebuilt game for new saves. See [mastery and response](docs/mastery-and-response.md).

Combat/UI update (2026-10-23): rebuild the game to use the ten-slot **1–9, 0** action bar. Drag slots to swap, or drag spell cards from **N** onto the bar. **F5** saves per-class layouts; **F9** reloads them. Only **Esc** blocks local movement/combat; other windows remain live, so enemies can still attack while you inspect equipment or talents. The fourth action is now class-specific healing, defense or sacrifice. See [combat controls](docs/combat-controls.md) for cast times and interruption rules. Existing historical checkpoints above describe their original builds.

| Key | Action |
| --- | --- |
| C / I or B / J / M | Character equipment / item bag / journal / atlas |
| Escape | Open/close the live game menu; the world continues |
| F11 | Toggle borderless fullscreen/windowed |
| Left click | Use UI buttons, select items, click action slots or place a map waypoint |
| Drag item | Move/swap bag cells, equip into a compatible slot, or remove gear into the bag |
| Right-click item | Equip, remove, or drink; does not rotate the camera over a window |
| Split half | Split the selected potion stack into a free bag cell |
| Sell one / Buyback item | Sell from the selected bag cell / reclaim one at its sale price |
| Right click on atlas | Clear the waypoint |
| E in the shop / shop X | Close trade; the bag/character can remain open |
| Character < / > / Front | Rotate the outfit preview / restore front view |
| R | Reset the current session, including enemies, quest, and reward |
| Enter while defeated | Return to Dawnwatch while preserving earned progression and loot |
| F5 / F9 | Save / load while the game has focus |
| Q | Use a healing potion; full health does not consume one |
| G | Switch owned swords; re-equip the starter sword when unarmed before the reward |
| F2 | Hide / restore the HUD for art inspection |
| F3 | Show completed-frame draw calls, GPU milliseconds and mesh KiB |

The menu and every panel keep combat active. Press **C then I** to open the character on the left and bag on the right together. Each X or hotkey closes only its own window. These side windows allow keyboard movement/combat; mouse orbit and zoom work over the visible world. The menu, atlas, journal and shop capture movement/combat commands until closed. Escape opens the menu and preserves the side windows for returning; it closes an active trade. Inventory details compare the selected item with worn gear and provide Equip, Unequip or Drink actions. Invalid drops leave the inventory unchanged. Closing a window, Escape, focus loss or a display resize cancels the active drag. C and the world show the same outfit; removing clothing leaves neutral underclothes. The atlas has generated terrain/landmarks, live markers and a traversable-ground waypoint. See [interface details and references](docs/interface.md), [gameplay rules](docs/gameplay.md) and the [manual smoke test](tests/manual-smoke.md).

Start a camera orbit by pressing the right mouse button over the world. A press that starts on a side window or interactive HUD control stays captured until release, even when the pointer leaves it. After Alt-Tab or a display change, release and press again to resume orbit. Panel transitions and loading invalidate old hit regions so the next click cannot activate a hidden item or menu button.

F11 cancels an item drag before processing a simultaneous release, preventing accidental equipment changes during the display transition. Defeat closes the current central panel to show the recovery prompt. **Enter** still returns you to Dawnwatch if you reopen the menu, atlas or journal while defeated; quests, equipment, gold and loot are retained.

After a fatal hit, enemy warning cones must disappear immediately and strike poses must settle. There must be no final enemy movement/separation step after defeat, including when several enemies attack together. Loading a defeated save must not restore a frozen swing or warning. Manual check 69 covers these paths; automated validation is logged in `defeat-fixes-validation.log` in each Ninja build directory.

## 7. Save files

The build configures saves under the source checkout's `saves` directory, currently `D:\Mediterranean\saves`. Warrior retains `patrol.save`; the other classes use `hero-1.save` through `hero-10.save`. F5/F9 target the selected class. These paths are independent of the shell's working directory and ignored by Git.

Save version 12 appends a validated `APPEARANCE` record (skin, hair, tunic palette indices). Versions 1–11 migrate to the original appearance; reset retains the chosen look. Version 11 adds class, nickname and seven frontier assignments in a validated `PROFILE` record. Versions 1–10 retain their progression and migrate to Warrior / Frontier guard. It stores the original quests, exact bag cells/split stacks, ten worn slots, purchase counts in `SHOP`, merchant-held item counts in `BUYBACK`, active talents in `BUILD`, three saved allocations in `LOADOUTS`, remaining gold, enemy identities/behavior/windups/facing, loot, health, position and cooldowns. Gold equals campaign rewards/loot minus purchases plus the value of current buyback items. Player-owned plus merchant-held gear must agree with campaign rewards and purchases. XP/levels derive from completed objectives; selling quest gear does not remove XP. Protection comes from worn gear and learned talents.

Versions 1–3 migrate potions, rewards and sword selection; earned ward armor initially equips, placing the tunic in the bag. Version 4 retains exact old bag/gear placement with empty head/off-hand slots and fresh stock. Version 5 retains all six original slots, bag cells and purchases; versions 1–5 start with empty buyback. Versions 1–6 receive the four new travel pieces once; later saves preserve all ten slots. Versions 1–7 start with earned talent points unspent; versions 8/9 retain their active build. Versions 1–9 start with empty loadout slots. Versions 1/2 also migrate the third raider to a captain at the same health fraction. An old actor position inside the newly added counter moves to its nearest free edge.

Camera, jump, target, panels, build previews/confirmations, preview rotation, unfinished channels and sparring rounds reset; health and consumed resources persist. Invalid IDs, slots, duplicate gear, bad stacks, stock, receipts, buyback credits, campaign-inconsistent ownership or invalid/overspent talent allocations reject the whole load. **R** resets the session, including saved loadout slots, without erasing the existing save file; a later **F5** replaces it. See [gameplay.md](docs/gameplay.md) for detailed migration and build rules.

If you move the source checkout, reconfigure and rebuild so the compiled save path points to the new location.

## 8. Troubleshooting

| Symptom | What to check |
| --- | --- |
| `CMake was not found` | Verify the C++ CMake component in Visual Studio Installer, or an existing CMake installation on PATH. |
| No compiler or Windows SDK found | Verify the MSVC and Windows SDK components; configuration must succeed before building. |
| MSBuild reports access denied to `AppData/Local/Microsoft SDKs` | Use `-Backend Ninja`; it uses the installed compiler without MSBuild's per-user SDK lookup. No folder permissions or machine settings need changing. |
| Ninja prints every included header or misses header edits | Reconfigure with the current root CMake files. The project probes the raw localized MSVC dependency prefix. Clean and rebuild the generated Ninja output once if it was built with the old configuration. |
| PowerShell refuses to execute the script | Use Visual Studio's Open Folder workflow. Changing machine execution policy is not required by this guide. |
| CMake reports a generator/cache mismatch | Do not reuse a cache from another generator or checkout. Use the intended build directory; historical caches from `origin/C++` are not valid inputs. |
| The wrong program starts | Select `RPGNative.exe` in Open Folder mode, or set `RPGNative` as the startup project in solution mode. |
| Start shows `RPGNative.sln` and debugging cannot start | Follow the quick recovery steps at the top of this guide: open the `.sln` through **File > Open > Project/Solution**, then select the **RPGNative** C++ startup project. |
| Searching for `RPGNative` shows no results in Solution Explorer | Clear the search using **X**. Search filters the displayed tree; it does not select an executable. |
| Startup reports a DirectX error | Record the operation and HRESULT shown in the dialog and check Debug output. The renderer requires DirectX feature level 11.0; this is more specific than the installed DirectX version. |
| Shader compilation fails | Read Debug output for the HLSL compiler message; shader source is embedded in `engine/SceneShader.h`. |
| Game freezes when another window is focused | This is intentional suspension. Return focus to the game to resume. |
| Save/load fails | Check the configured project `saves` directory and the in-game message. Invalid files are rejected. |
| Shop gear is unavailable | Hand in the frontier patrol, check price/stock and approach the quartermaster while alive and grounded. Bought gear appears in the bag; equip it explicitly. |
| Tests fail | The helper stops before launching. Read the CTest failure output; do not treat a completed compilation as a passing test run. |

When reporting a failure, include the configuration (Debug or Release), how you opened the project, the command or steps used, and the first meaningful error message. Record actual test outcomes in [progress.md](progress.md).
`effects-preview.wav` now previews layered swings, impacts, spell chimes, potion bubbles and movement textures. Manual check 104 covers the new sound design. Preview order: Strike, Heavy, Enemy, Hit, HeavyHit, Hurt, Interrupt, Mend, Potion, Step, Jump, Land, Dash. The preview contains raw samples; the game applies its overlap-safe effects gain and volume control.
Movement tuning: jump flight now lasts 0.60 s with a 1.08 m apex. Direction+Space from rest gives a takeoff push; running jumps preserve momentum and Shift changes airborne speed only on the next takeoff. Manual check 106 covers control feel and landing poses. Validation logs: jump-weight-validation.log in each Ninja build directory.
Jump chaining: tap Space up to 120 ms before landing to launch again at contact. The queued press expires or clears on focus suspension, movement-capturing menus, defeat/respawn and loading. Manual check 107 covers chaining; jump-buffer-validation.log records regression results.
Movement presentation: reversals now face the actual travel direction while momentum brakes; acceleration/braking add a bounded torso lean. The camera follows only 35% of jump height. Manual check 109 covers live reversals, collisions and camera comfort; validation logs are locomotion-weight-validation.log.
Audio mix update: combat-mix-preview.wav is a seven-second effects-only audition of varied steps, repeated strikes, a heavy impact/interrupt and recovery spells. Runtime effects now use active-voice gain budgeting rather than permanent twelve-voice attenuation. Manual check 110 covers live listening; tests remain master-muted.
Skill 3 (Dash) now moves continuously for 0.28 seconds across 3.5 m with a dedicated pose and swept collision. It is no longer instant displacement. Movement-capturing panels/focus loss cancel the burst; cooldown remains spent. See manual check 111 and timed-dash-validation.log. FootPlacementTests writes dash-start.png, dash-peak.png and dash-finish.png.


Class action inspection: compare keys 1 and 2 on different classes, then use 4 while injured. Quick casts should be compact; heavy casts should show preparation, release and follow-through. Open Esc or N during a cast and watch the arms settle; F9 must clear the pose. Jump and cast at a grounded enemy: the trace should leave the left palm and end on the target. C must show the same cloth color as the selected class. See manual checks 181–182 and `docs/classes-and-campaign.md`. `ActionClipTests` writes 44 `action-clip-check/<class>-<phase>.png` views (class IDs 0–10; phases preparation/release/follow-through/restoration).
## Performance baseline reports

Normal play defaults to [60 FPS](#choosing-a-gameplay-frame-limit), with 30 FPS in character selection/creation and no rendering while unfocused or minimized. VSync remains enabled and may limit delivery further. F3 shows GPU frame time and drawing counters. Static far-shadow caching preserves the image while reducing repeated scenery drawing. See [GPU work budget and acceptance](docs/gpu-work-budget-2026-11-26.md) for measurements and CPU/memory tradeoffs.

Memory diagnostics: build `MemoryLifetimeTests`, then run it from the build directory. `--soak` exercises 18,000 rendered frames of movement, four-class combat, panels and muted native sound; `--isolate-platform` distinguishes hardware DXGI handle retention from engine resources. Run native checks serially. See [resource lifetime measurements and limitations](docs/memory-lifetime-2026-11-26.md). Tests use isolated snapshots and do not write player saves.

Benchmark modes intentionally bypass the interactive FPS limit. For a same-build cache comparison, run `build-ninja-release/RPGNative.exe --benchmark-suite-1080p-uncached build-ninja-release/shadow-reference.txt`, then `build-ninja-release/RPGNative.exe --benchmark-suite-1080p build-ninja-release/shadow-cached.txt`. Each report includes cache hits, rebuilds and avoided triangles, plus four PNGs. Use Release for performance measurements; these modes do not write player saves.

Add `-Benchmark1080p` alongside `-BenchmarkSuite` to measure exact 1920x1080 render buffers and save four reference PNGs. This remains a hidden diagnostic run. The report is `Release-benchmark-suite-1080p.txt`; capture filenames append `.scene-0.png` through `.scene-3.png`. Capture encoding is excluded from the measured frames.

Run `scripts/build-native.ps1 -Backend Ninja -Configuration Release -BenchmarkSuite` for the reproducible four-workload report. See [performance baseline and clock audit](docs/performance-baseline.md) for interpretation, first measurements and limitations. Reports distinguish missing GPU observations from zero cost and include tail timings and adapter metadata.


Class techniques (2026-10-25): fresh action bars bind the fifth class action to **6**. Existing layouts are preserved; open **N** and drag the rightmost spell card onto any action slot. **5** remains the potion. See [class techniques](docs/class-techniques.md) for contact effects, casting rules and save-version compatibility.


## Gameplay performance report (2026-11-30)

Use the Release executable for ordinary play/performance comparisons; Debug is for
breakpoints and diagnostics. From a PowerShell terminal in the repository root:

```powershell
.\build-ninja-release\RPGNative.exe --profile-session D:\Mediterranean\session-performance.txt
```

Play normally, then exit through the game to write the report. It includes active
frame intervals, update/audio/render/GPU-wait phases, stall counts, adapter data
and final memory. Alt-Tab/minimize gaps are excluded. No frame-by-frame disk I/O
is performed. The directory containing the report must already exist.
See `docs/performance-review-2026-11-30.md` for measured improvements and limits.

Character creation: continue to the appearance page and select Male / Female
(Russian labels are localized). Save version 25 persists the choice. Earlier
saves load as male; changing class or randomizing colors preserves the selection.
