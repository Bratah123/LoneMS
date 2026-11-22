--!strict
-- The Gate (9071004), hidden and opened by the lobby gate portals: the tier's courses, spoken by Spiegelmann
local monsterPark = require("lib/monster_park")
local partyQuest = require("lib/party_quest")

local speaker = npc:speaker(monsterPark.npc.spiegelmann)
local tier = user:monsterParkTier()
local courses = user:monsterParkCourses()
if tier == nil or #courses == 0 then
	speaker:sayOk(monsterPark.text.noCourse)
	return
end

local choices: { string } = {}
for _, course in courses do
	table.insert(choices, `{course.name} (Lv. {course.levelMin}-{course.levelMax})`)
end
local text = `{monsterPark.text.chooseCourse}\r\n{monsterPark.entriesLine(user)}\r\n`
	.. `Every member needs a #b#t{tier.ticket}##k. You have #b{user:itemCount(tier.ticket)}#k.#b`
local course = courses[speaker:askMenu(text, choices) + 1]
if course == nil then
	return
end
partyQuest.start(speaker, user, course.event)
