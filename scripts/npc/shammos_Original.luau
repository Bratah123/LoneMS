--!strict
-- Shammos (2022003), Spiegelmann's Guest House (910002000/910002020) and El Nath Chief's Residence (211000001): PQ entry and Mark exchange
local partyQuest = require("lib/party_quest")
local shammos = require("lib/shammos")

local daily = partyQuest.dailyLine(user, shammos.event)
local greeting = "Har har... Rex's seal is weakening in the Ice Ravine. Will you escort me down there?"
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(greeting, {
	"Enter Resurrection of the Hoblin King",
	"Exchange Hobb Warrior Marks",
	"What is this place?",
})
if choice == 0 then
	shammos.enter(npc, user)
elseif choice == 1 then
	shammos.exchange(npc, user)
elseif choice == 2 then
	shammos.explain(npc, user)
end
