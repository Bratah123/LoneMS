--!strict
-- Wonky the Fairy (2013000), Intermediate Guest House 910002010: Remnant of the Goddess entry
local orbisPq = require("lib/orbis_pq")
local partyQuest = require("lib/party_quest")

local rules = orbisPq.rules

local function explain()
	npc:sayNext(
		`The Goddess Minerva sleeps in her tower, and her statue lies in pieces. A party of #b{rules.memberMin} to {rules.memberMax} adventurers of level {rules.levelMin} or above#k can go in and wake her.`
	)
	npc:sayNext(
		"Chamberlain Eak waits on every floor. Find the Goddess's record for today in the Lounge, leave the right cats alive in the Storage, gather the pixies' small pieces on the Walkway and find the right platforms On the Way Up. Each floor gives you a piece of the statue."
	)
	npc:sayOk(
		`Place the four pieces in the Central Hall, then defeat Papa Pixie in the Garden for the Grass of Life, all within {rules.timeLimit // 60} minutes. A party may enter {user:partyQuestLimit(orbisPq.event)} times a day.`
	)
end

local greeting = "I'm hungry hungry hungry! Anything to eat?"
local daily = partyQuest.dailyLine(user, orbisPq.event)
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(greeting, { "Enter the Tower of Goddess", "What is the Remnant of the Goddess?" })
if choice == 0 then
	partyQuest.start(npc, user, orbisPq.event)
elseif choice == 1 then
	explain()
end
