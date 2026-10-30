--!strict
-- Victoria Island or Bust! (32216), start script, Sugar (10306) on the
-- Sangri-La (4000032). The job choice goes to QR 1406, which the Lith Harbor
-- instructor quests 1401-1405 read
local island = require("lib/maple_island")

local me = { playerSpeaks = true }

npc:sayNext(`You d-defeated the monsters, and you really helped me out, too, #b{user.name}#k. You seem r-ready to pick a Job. Did you decide which one you want?`)
npc:sayNextPrev("Huh? Job?", me)
npc:sayNextPrev("There are five different Explorer Jobs. You can advance to them on Victoria Island. Hm, I think they were... Warrior, Magician, Bowman, Thief, and Pirate.")
npc:sayNextPrev("What are they like?", me)
npc:sayNextPrev("Let's see. Warriors have great strength and defense, so they excel at close-range combat. Magicians use magic, so they f-favor intelligence over power, and they're good at long-range combat against multiple enemies.")
npc:sayNextPrev("B-bowmen are also good at long-range combat. They shoot arrows from afar and can keep enemies at a distance. And, let's see... Thieves are close-range, like Warriors, but they focus on speed instead of strength.")
npc:sayNextPrev("Finally, Pirates... are Pirates. Some use their fists in close-range combat, others shoot guns or cannons from afar. Their attacks are pretty fancy, either way.")

local jobs = { "Warrior", "Magician", "Bowman", "Thief", "Pirate" }
local choice = npc:askMenu("If you pick your Job right now, the captain offered to contact your new job instructor as soon as we arrive.", {
	"Warrior, powerful and defensive",
	"Magician, intelligent and magical",
	"Bowman, long-ranged and controlled",
	"Thief, speedy and sneaky",
	"Pirate, fancy and unique",
})

npc:sayNext(`Oh, t-totally! #b{user.name}#k, you'll make a great {jobs[choice + 1]}!`)
if not quest:forceStart() then
	return
end
user:quest(island.quest.jobChoice):setRecord(tostring(choice + 1))
npc:sayNext("The ship is ready to set sail!")
quest:complete()
-- The island's quest EXP ends below that level, so the ship gives the rest
user:gainExp(user:expToLevel(island.kJobAdvancementLevel))
user:warp(island.field.lithHarbor, 0)
