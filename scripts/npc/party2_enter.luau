--!strict
-- Red Sign (2040034), Dimensional Crack in Spiegelmann's Guest House: Dimensional Schism entry and the Broken Glasses
local ludibriumPq = require("lib/ludibrium_pq")
local partyQuest = require("lib/party_quest")

local glasses = ludibriumPq.item.brokenGlasses
local record = ludibriumPq.record

local function giveGlasses()
	local quest = user:quest(ludibriumPq.pquest)
	if quest:getEx(record.have) == "1" then
		npc:sayOk("You already have the glasses I can give.")
		return
	end
	local clears = tonumber(quest:getEx(record.clears)) or 0
	local needed = ludibriumPq.rules.glassesClears
	if clears < needed then
		local left = needed - clears
		npc:sayOk(
			`Clear the Dimensional Crack #b{left}#k more {if left == 1 then "time" else "times"} and I will give you the #t{glasses}#.`
		)
		return
	end
	if not user:exchange({ [glasses] = 1 }) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	quest:setEx(record.have, "1")
	npc:sayOk(`You have mended the Dimensional Crack {clears} times. Take these #t{glasses}#.`)
end

local function explain()
	npc:sayNext(
		"Monsters from another dimension are pouring into Ludibrium through the Dimensional Crack. A party of #b3 to 6 adventurers of level 50 or above#k can go in and close it."
	)
	npc:sayOk(
		`Inside you will defeat the Ratz, clear the monsters behind five doors, find the hidden portals on the boxes, defeat Rombad, solve a quiz and defeat #bAlishar#k, the gatekeeper, all within 20 minutes. After {ludibriumPq.rules.glassesClears} clears I will give you #t{glasses}#. A party may enter {user:partyQuestLimit(ludibriumPq.event)} times a day.`
	)
end

local greeting = "You may not go higher than where you are right now."
local daily = partyQuest.dailyLine(user, ludibriumPq.event)
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(
	greeting,
	{ "Enter the Dimensional Crack", `Receive the #t{glasses}#`, "What is the Dimensional Crack?" }
)
if choice == 0 then
	partyQuest.start(npc, user, ludibriumPq.event)
elseif choice == 1 then
	giveGlasses()
elseif choice == 2 then
	explain()
end
