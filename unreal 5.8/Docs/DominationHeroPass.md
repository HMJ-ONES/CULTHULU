# Domination hero review

The handoff at a117a72 matches the published 0cef113 tree. This review uses the roster notes, character definitions, active registry, motion authoring scripts and runtime overrides. Rankings reflect source evidence and implementation risk. They are not playtest results.

## Highest priorities addressed

1. **Cthulhu Avatar** changed. Nightmare Veil could apply four seconds of fear. Hastur F has two seconds and Rhan R has 2.5. Keep the 0.55 s warning, 18.6 m disk and 15 s cooldown. At impact the server requests 2.5 s alone or 1.25 s within 18 m of a living, actionable ally with clear visibility between centers. Existing resistance and recovery rules still apply. The v008 wing spread crests as the eye shuts. Grouping reduces fear but risks catching both allies. Preserve Tentacle Slam.
2. **Yog-Sothoth** changed. Folded Rift used ordinary center falloff. Keep the 0.50 s warning, 105 authored power, 17.05 m disk and 14 s cooldown. Place the thick crest across a rotation route. Moving either way reduces exposure, reaching half at center and edge. The crest is at 12.06 m measured to contact. The theoretical uniform disk mean stays at two thirds. Actual damage depends on positioning and collision. The v002 right fan meets the split wave. Preserve Gate pull and lip.
3. **Shoggoths** changed. Formless Renewal shared the generic heal burst. Keep the instant rescue and only knit after positive health change. The v005_r2 hand spread peaks 0.16 s into recovery. The paired strands use the accepted positions and carry no further healing. Self casts show the knot alone. Keep Q’s distance warning. F has 90 authored power, 24 m reach and 13 s cooldown compared with Yig’s 85 / 34 m / 13 s and Hydra’s 150 / 14 m / 16 s. Hero healing still caps at 4.5% under pressure and 10.5% otherwise, before missing health.

All three use the existing burst limit and audio path. A release sound describes a cast, never proof of a hit.

## Decisions for the other thirteen

| Hero | Decision and rationale |
| --- | --- |
| Mi-Go | Changed. Keep the single bank, 0.20 s tell and 75% damage scale. Sweep the unused part of the server tick after wall contact. A 0.18 s fork and brief chirp mark the actual outgoing direction. |
| Dagon | Changed. The blocking rim and four draining shell ribs appear on both faces. The fallback stone fills the box. Keep crest, whip and physical placement. |
| Nyarlathotep | Changed. Borrowed Face waits for its approved mesh until the 50 ms cutoff. Hide expired likenesses locally and prevent clock corrections from replaying the feint. |
| Yig | Changed. Coiling Remedy winds jade strands up the confirmed patient. Keep the multipart strike and split fang budget. Check both launch lanes near cover. |
| Nodens | Changed. Paired crescents mark Hunter’s Wake and break into low foam at impact. Keep the mounted procession. New mount footwork needs synchronized rider and mount clips. |
| Nug & Yeb | Changed. Pool rims indicate team and ownership, the inner arc drains over 3 s and the jet uses its server expiry. Keep the six-charge acid loop and existing paired assets. Independent body accents need new paired clips. |
| Mother Hydra | Changed. Brine Blessing sends an outward wave at the patient and a silent return at Hydra only on actual shared healing. The local Fishman binding is excluded from publication. Verify on the approved desktop install. |
| Rhan-Tegoth | Changed. Fossil Veil erodes from five marks to three to one while keeping its distance choice. Static binding needs a rig and clips for articulated weight shifts. |
| Sghllor | Changed. Confirmed prism mist contracts over the final Fracture windup. Server expiry runs independently of visual meshes. Static binding needs a rig and clips for independent folds. |
| Ghatanothoa | Changed. Petrifying Gaze shows an eye and a look-away cue for exposed opponents in its path. Preserve the facing counter. Static binding needs a rig and clips for head tracking. |
| Hastur | Changed. Keep the Curtain lane payoff, align the end ring and strands with the physical radius and use the replicated contact offset for beam releases. Static binding needs a rig and clips for cloth movement. |
| Bokrug | Changed. A fixed rim and shrinking countdown replace the expanding warning. Keep Drowned Stone’s contact rule. Static binding needs a rig and clips for planted strides. |
| Shub-Niggurath | Changed. Three forked roots mark one Brood Surge eruption. Preserve the Domination summon conversion and Fertile Rot. Static binding needs a rig and clips for articulated brood motion. |

## Windows acceptance checklist

Run the canonical validator before building CultUlhuEditor Win64 Development in UE 5.8.3. Run the match automation containing VerifyBotAbilityOpportunity. Then swap host and guest, repeating in both V views.

- Verify owner-only appendages, correct sides, unchanged collision and return to locomotion after a dash, stun, death or interrupted cast. Check that the remote player sees only the world body.
- Cross Yog’s center, thick ring and rim with equal targets. Expect one release and highest damage at the thick ring. Move behind cover and verify no false hit. Check friendly cyan and hostile orange warnings.
- Enter Cthulhu’s eye alone, beside an ally, across a wall and just beyond 18 m. Only the close unobstructed pair gets reduced fear. Check the hard-control recovery window against a second caster.
- Use Shoggoths F on a wounded ally on stairs, on self, through cover and at full health. Expect one cooldown and one recovery sound only on success. The strands should fade by 0.36 s and the knot by 0.61 s.
- Overlap Hunter’s Wake and Brood Surge on point. Expect paired crescents to break at 0.50 s and three forked roots to rise from one strike at 0.55 s. Verify the outer team rims remain readable, with one release per cast and no false hit on an empty point.
- Heal with Yig and Hydra. Expect coils on Yig’s patient and a rising tide on Hydra’s. Wound Hydra and top off a partly injured ally to see the smaller return. Repeat with a full-health caster, a deeply injured ally and a full-health target. Confirm no false inward wave or duplicate sound.
- Cast Borrowed Face as host and guest. Delay model availability until midway through the warning, then repeat with less than 50 ms remaining. Only the first should produce a likeness. Verify that cancellation and expiry hide the ghost even with delayed actor destruction, leaving only the real marked eruption.
- Land Bokrug’s stone on an open floor, slope, wall and enemy. Only clean floor landings should show the 0.55 s countdown. Check the 3.2 m rim, cover, evade and height rejection. The release splash alone does not confirm a hit.
- Compare twin pools as owner, teammate and opponent. Expect lime inward marks, cyan rims and coral rims respectively. The outer radius stays fixed as the inner arc drains. Collect six own pools and fire twice across separate charge cycles. Check for stale endpoints, vent alignment in both views and recovery after cancellation.
- Mark a hero with Pulse. Expect the crossed mist to contract during the final 0.36 s of the 2.2 s mark. Refresh it, break sight behind a wall, die and respawn. Verify no stale mark survives a life change. A blocked Fracture must leave the mark intact until expiry.
- Aim Yellow Curtain and Prism Fracture into open space, stone and a hostile veil. Under packet delay the guest should see no release beyond the confirmed stop. Compare hit counts before and after. Yellow Curtain’s thick rails still mark the inner 35% of its radius.
- Face Ghatanothoa’s charging eye in the open, behind cover and just off its line. Only the exposed enemy in the lane should see LOOK AWAY during the 0.34 s charge. On a clean hit with fresh server facing, turning more than 60 degrees away should reduce base stun from 1.25 s to 0.65 s.
- Cast Rhan’s Fossil Veil close on level ground and again beyond 5 m. Watch both rows of bars for 12 s or chevrons for 7.5 s. Three marks per row signal 2 s remaining, one signals 1 s. The outer outline should remain until expiry. Break it early and verify no warning reappears.
- Place Dagon’s shell on level ground and at elevation. Inspect from both faces as host and guest. At half integrity expect two luminous lower ribs per side, with the full blocking rim visible until break or expiry. Check that the rim and collision disappear together at break.
- Bank Mi-Go Q shallowly at 30 and 120 server Hz. Expect one fork at the wall and the same second-leg reach. Put a barrier immediately around the corner and verify it stops the cast. A head-on wall impact must produce no fork. The original Mi-Go roster note describes the earlier discarded travel and generic contact cue.
- Repeat under latency and simultaneous casts on point. Record input to server acceptance separately from acceptance to visible and audible feedback. Compare frame times, occlusion and sound overlap before drawing performance conclusions.
- Overlap five spell cues at different distances in each PIE world. Expect the four nearest to prevail after a 10 ms fade, with owner hit, block and kill feedback still audible. Check the audio debugger after a second of silence for lingering procedural voices and listen for clipped tails.
- Rebuild host and guest together for the burst RPC change. With a synced clock and 100 ms one-way delay, Mi-Go’s fork should have roughly 80 ms left on arrival. Beyond 180 ms expect neither a fork nor a late chirp. Check both V views and compare Folded Rift crest timing against the host.
- Flood the point with contact sparks in both V views. With 20 ordinary bursts live, two signature releases and two charging tells should still fit. At 24 active effects a nearby cast can still sound. Check that expired events stay silent.
- Strike Rhan’s veil and Dagon’s shell from both sides and above. Look for a 230 ms ripple parallel to the struck surface. A breaking shot should instead scatter four arcs over 420 ms with a falling tone for attacker and defender. Natural expiry should be silent.
- As Yog-Sothoth, dash just before Gate Collapse releases. In both V views check for a cancelled charge and no recoil. Repeat after release and expect the projectile to continue. Delay motion delivery beyond a swing and confirm no replay. Delayed rock, minion and wave lifts should retain the hold until released.
- Stand inside a hostile Folded Rift or Nightmare Veil and turn away from its center. Expect a timed RIFT or FEAR label above the reticle in either V view. Move fully beyond the rim, above the vertical reach or behind solid cover. The offscreen warning should disappear. Two overlapping disks should use separate rows.
- Rebuild host and guest together for the initial disk timestamp. At 100 ms one-way delay with synchronized clocks, Folded Rift should arrive with roughly 400 ms left of its 500 ms tell. Check that the ring retires after the active window even when actor destruction arrives late.
- Rebuild both peers and run CultUlhu.Menu.AttackSignals. Gaze should ignore allied veils and veils behind the defender. A defending veil in front should suppress LOOK AWAY without losing integrity during the warning. Turn past 60 degrees and back during the charge. The instruction should clear and return while the lane is exposed. Keep looking away through contact for the server to judge the turn.
- As Hydra, Yig and Shoggoths in both V views, aim across overlapping injured allies. Check the ready healing card for the first ally’s name, SELF on empty ground, full-health status, ALLY ONLY on a living enemy and NO REACH for a distant ally. Confirm the server rechecks on cast and only a real heal replaces the label with a cooldown.
