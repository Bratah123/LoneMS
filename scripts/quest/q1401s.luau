--!strict
-- Warriors of Perion (1401), start script, Dances with Balrog (1022000). Starts
-- when QR 1406 is 1 (the job chosen on Maple Island). Accepting takes the user
-- to the Warriors' Sanctuary, any other choice rewrites QR 1406
local island = require("lib/maple_island")

local warriorsSanctuary = 102000003

npc:sayNext("So, you are the person Mai recommended. You seek to become a Warrior, am I right? I am Dances with Balrog, the Warrior Job Instructor. I instruct newcomers in the ways of battle.")
npc:sayNextPrev("How much do you know about Warriors? Warriors have great strength and high HP, and face their enemies up-close with powerful attacks. Sounds fun, right?")
if npc:askAccept("You look like you are more than qualified. If you wish to become a Warrior, I welcome you. If you accept, I will use my power as the Job Instructor to bring you to the #bWarriors' Sanctuary in Perion#k right away. #rThere are still paths for you even if you change your mind.#k") then
	if quest:start() then
		user:warp(warriorsSanctuary)
	end
	return
end

-- The other instructors, in QR 1406 order (2 to 5)
local paths = {
	{ job = "Magician", instructor = "Grendel the Really Old", field = 101000003 },
	{ job = "Bowman", instructor = "Athena Pierce", field = 100000201 },
	{ job = "Thief", instructor = "the Dark Lord", field = 103000003 },
	{ job = "Pirate", instructor = "Kyrin", field = 120000101 },
}
local choice = npc:askMenu("You do not wish to choose the path of a Warrior? Very well. There are four other paths you can choose.", {
	"Magician",
	"Bowman",
	"Thief",
	"Pirate",
})
local path = paths[choice + 1]
npc:sayNext(`Do you want to go the way of the {path.job}? I'll admit I'm disappointed, but I'll respect your decision and send you to #b{path.instructor}#k.`)
user:quest(island.quest.jobChoice):setRecord(tostring(choice + 2))
user:warp(path.field)
