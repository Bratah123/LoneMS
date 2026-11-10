--!strict
-- The 5 Paths (1400), start script, Mai (12100): the job choice goes to QR 1406
local advancement = require("lib/job_advancement")
local island = require("lib/maple_island")

npc:sayNext("Hmm, you're making good progress with your leveling. Have you decided on which job you want to take? You could be a Warrior with great strength and high HP, a Magician with many spells, a Bowman that shoots arrows from afar, a Thief that uses quick, sneaky attacks, or a Pirate with all kinds of flashy chain skills... There are so many!")

local choice = npc:askMenu("If you go to Victoria Island, you can advance to the job of your choice by going to the right Job Instructor. But before that, lemme know which one you're interested in, and I'll send #bthem#k a letter of recommendation. That will make it easier for you to advance! So, which job will you choose?", {
	"I want to be a mighty Warrior!",
	"I want to be a mystical Magician!",
	"I want to be a sharp-shooting Bowman!",
	"I want to be a sneaky Thief!",
	"I want to be a swashbuckling Pirate!",
})

local path = advancement.firstJobPaths[choice + 1]
if path == nil or not quest:forceStart() then
	return
end
user:quest(island.quest.jobChoice):setRecord(tostring(choice + 1))
quest:complete()
npc:sayNext(`A {path.name}, huh? Okay, I'll send my recommendation to #b{path.instructor}#k, the {path.name} Job Instructor.`)
npc:sayOk(`They will contact you when you reach Lv. 10. Become a great {path.name}!`)
