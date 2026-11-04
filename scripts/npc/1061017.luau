--!strict
-- Tristan's Spirit (1061017), Tristan's Tomb (105100101): the truth of Tristan's Spirit (2634)
local dualBlade = require("lib/dual_blade")

local quest = user:quest(dualBlade.quest.tristansSpirit)
if quest.state ~= dualBlade.kStarted then
	npc:sayOk("Ugh...")
	return
end
npc:sayNext("The truth has been clouded, by one who has lost his courage and by another whose evil twists all of history...")
npc:sayNextPrev("It is not Jin's fault. We all underestimated the enemy... Jin, the previous Dark Lord, and I... We were all too arrogant. We thought we could outfox the enemy, but the enemy outfoxed us, with his special skill #rpossession.#k")
npc:sayNextPrev("Instead of possessing one of us, he possessed little Syl, who hid outside the door. We had not warned her, so she did not know to shield her mind... I'd never seen such a cold smile on her face as when she was possessed.")
npc:sayNextPrev("With little Syl as hostage, what could we do? The enemy slew Sung, the previous Dark Lord, then me. Our plan fell so easily to that #revil in the guise of a child.#k")
npc:sayNextPrev("The enemy left Jin alive to teach the world a lesson. The enemy left Lady Syl alive as a reminder of our weakness. After that, Jin was forced to pursue the enemy secretly. So little Syl has been left to believe a lie.")
npc:sayNextPrev("That is the truth of what happened that day.")
if not quest:complete() then
	return
end
npc:sayNext("How sad and cruel, the events of that day. The trickery of the enemy is unparalleled.")
npc:sayNextPrev("If any do not believe, show them my Keepsake as proof. Mu Young will have it.")
