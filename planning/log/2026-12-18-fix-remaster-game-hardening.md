# 2026-12-18: game crash fixes from the remaster (`fix/remaster-game-hardening`, PR #326)

Back-ported from the Vulkan remaster (`c5bc87466..043494543`): guards for
mission, mod and ABL data out of range (squads, drop zones, pilots,
objectives, trigger handles, roster index, turret weapons and controls,
artillery explosions and sensors, vehicle components, ammo types), a
mover that was not created, missing layout buttons and screens. The
terrain-grid debug overlay no longer clears the move paths. Gameplay
fixes that change play (unarmed status NaN, hit table exhaustion, ABL
pushByte, msl frame clamp, special-area cells) are held for a decision.
`[STATEHASH]` unchanged at 3000 frames, GL and GLES.
