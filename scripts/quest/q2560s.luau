--!strict
-- The Monkey of Destiny (2560), start script, Monkey (1096003) in Shallow Beach (3000100)
npc:sayNext("Ooook! Ook! Ook!")
npc:sayNextPrev("Well, that hit the spot, but... I still don't understand what happened. Where's the ship? Hey, do you know what happened to me?", { playerSpeaks = true })
if not npc:askAccept("Oook! (The monkey nods. Does he really know what's going on? Couldn't hurt to ask.)") then
	npc:sayOk("Ook! Ook! (The monkey looks very dissatisfied.)")
	return
end
if not quest:start() then
	npc:sayOk("Ook? (The monkey tilts his head.)")
end
