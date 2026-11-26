--!strict
-- Iceman (2159019), Spiegelmann's Guest House (910002000): The Ice Knight's Curse entry
local iceKnightPq = require("lib/ice_knight_pq")
local partyQuest = require("lib/party_quest")

local greeting = "It's so cold...someone please lift this curse on me..."
local daily = partyQuest.dailyLine(user, iceKnightPq.event)
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(greeting, {
	"Enter The Ice Knight's Curse",
	"What happened to you?",
})
if choice == 0 then
	iceKnightPq.enter(npc, user)
elseif choice == 1 then
	iceKnightPq.explain(npc, user)
end
