--!strict
-- Vita (2159006) in her vat (931000010-012): her first words, her story and warning, then the vat scene
local resistance = require("lib/resistance")

local step = resistance.tutorialKey(user, resistance.vitaKey)
if user.fieldId == resistance.field.laboratoryVat then
	resistance.breakVat(user)
	return
end
if user.fieldId ~= resistance.field.laboratory then
	npc:sayOk("Shhh! Please, be quiet. If Doctor Gelimer finds you here...")
	return
end
if step == "" then
	resistance.vitaCallsOut(npc, user)
	return
end
resistance.talk(npc, {
	"My name is #bVita#k. I'm one of #rDoctor Gelimer's#k test subjects. But that's not important right now. You have to get out of here before someone sees you!",
	{ me = "Wait, what are you talking about? Someone's doing experiments on you?! And who's Gelimer?" },
	"You've never heard of Doctor Gelimer, the Black Wings' mad scientist? This is his lab, where he conducts experiments...on people.",
	{ me = "Experiments...on people? Are you serious?" },
	"Yes! And if he catches you here, he won't be merciful. Get out of here! Quickly!",
	{ me = "What? But what about you?!" },
	"Shhh! Did you hear that? Someone's coming! It's got to be Doctor Gelimer! Oh no!",
})
resistance.setTutorialKey(user, resistance.vitaKey, resistance.vitaTold)
user:warp(resistance.field.laboratoryTalk, "sp")
