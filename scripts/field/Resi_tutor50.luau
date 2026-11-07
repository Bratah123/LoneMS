--!strict
-- Suspicious Laboratory (931000012): Vita begs the player to flee, and the player hits her vat
local direction = require("lib/direction")
local resistance = require("lib/resistance")

local vita = user:speaker(resistance.npc.vita)
direction.begin(user, { lock = false })
resistance.talk(vita, {
	"Whew, something must have distracted them. Now's your chance. GO!",
	{ me = "But if I flee, you'll be left here alone..." },
	"Forget about me. You can't help me. Doctor Gelimer would realize right away if I'm missing, and then he'd summon the Black Wings to look for us. No, forget me and save yourself. Please!",
	{ me = "I can't just leave you here! And you shouldn't give up hope so easily!" },
	"But it IS hopeless. I'm stuck in here. But thank you for caring. It's been a long time since anyone's been kind to me. But now, hurry! You must go!",
})
if not vita:askYesNo("#b(Vita closes her eyes like she's given up. What should you do? How about trying to break open the vat?)#k") then
	vita:sayNext("#b(You tried to hit the vat with all your might, but your hand slipped!)#k")
end
direction.finish(user)
if resistance.tutorialKey(user, resistance.vatKey) ~= resistance.done then
	resistance.setTutorialKey(user, resistance.vatKey, resistance.done)
	user:gainExp(60, true)
end
user:warp(resistance.field.brokenVat, "sp")
