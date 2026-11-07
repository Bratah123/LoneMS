--!strict
-- Suspicious Laboratory (931000011): Gelimer and Schiller talk, the lab shakes, and TalkInLab moves the client to 931000012
local direction = require("lib/direction")
local resistance = require("lib/resistance")

local gelimer = user:speaker(resistance.npc.gelimerLab)
direction.begin(user, { lock = false })
resistance.talk(gelimer, {
	"The experiment is going well, quite well. The endless supply of Rue is certainly speeding things along. Joining the Black Wings was a wise decision, a wise decision indeed. Muahaha!",
	{ npc = resistance.npc.schiller, text = "I say, you have great foresight about these things." },
	"The android the Black Wings wanted will be completed soon. Oh yes, very soon. Then, the next stage will begin! I will conduct an experiment wilder than their wildest dreams!",
	{ npc = resistance.npc.schiller, text = "Pardon? The next stage?" },
	"Teeheehee, do you still not comprehend what I'm trying to create? Look around! Here's a clue: it's eons more interesting than a simple android. Eons more interesting.",
	{ npc = resistance.npc.schiller, text = "What?? All these test subjects... I say, sir, just what are you planning to do?" },
	"Now, now, you may not understand the grandness of my experiments. I don't expect you to. No, I don't expect you to. Just focus on your job and make sure none of the test subjects run away.",
	"Hey... Did you hear that?",
	{ npc = resistance.npc.schiller, text = "Huh? Well... Now that you mention it, I do hear something. Yes, I do hear something..." },
})
direction.finish(user)
user:tremble(false, 500, 30)
if not user:showReservedEffect("Effect/Direction4.img/Resistance/TalkInLab") then
	user:warp(resistance.field.laboratoryVat)
end
