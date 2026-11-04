--!strict
-- Tristan's Pupil (2633), start script, Ryden (1057001)
npc:sayNext("What nonsense. Jin is a murderer, and Jeppi is protecting him. That's all there is to it... Isn't it?")
npc:sayNextPrev("...Fine. If there's a grain of truth in that story, someone else who lost his master that day would know. #bTristan#k fell with Lady Syl's father, and his apprentice, #bMu Young#k, still guards the #bBottom of the Temple#k deep in #bSleepywood#k.")
if not npc:askAccept("Go and talk to Mu Young. If he says Jin is innocent... well, I'll cross that bridge when I come to it.") then
	npc:sayOk("Afraid of what you might hear? So am I. Come back when you're ready.")
	return
end
if quest:start() then
	npc:sayOk("Sleepywood is southeast of Kerning City. Don't let me down.")
	return
end
npc:sayOk("You cannot go right now.")
