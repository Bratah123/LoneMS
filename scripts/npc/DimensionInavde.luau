--!strict
-- Piston (9020009) in Stormfront: Dimension Invasion and its clear count
local dimensionInvasion = require("lib/dimension_invasion")
local partyQuest = require("lib/party_quest")

local record = dimensionInvasion.record

local function clearCount(): number
	return tonumber(user:questEx(record.quest, record.normal)) or 0
end

local daily = partyQuest.dailyLine(user, dimensionInvasion.event)
local greeting = "We've got enemies on every world now."
if daily ~= "" then
	greeting = `{greeting}\r\n{daily}`
end
local choice = npc:askMenu(greeting, {
	"Begin Dimension Invasion.",
	"How many times have I defended Pantheon?",
})
if choice == 0 then
	partyQuest.start(npc, user, dimensionInvasion.event)
elseif choice == 1 then
	npc:sayOk(`You have defended Pantheon #b{clearCount()}#k times. It's rough going right now, let me tell you.`)
end
