--!strict
-- Von (2159018), Spiegelmann's Guest House (910002000): The Ice Knight's Curse entry, Cold Ice Fragment exchange
local iceKnightPq = require("lib/ice_knight_pq")
local partyQuest = require("lib/party_quest")

local greeting = "Please help my friend! They were cursed by the Ice Knight!"
local daily = partyQuest.dailyLine(user, iceKnightPq.event)
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(greeting, {
	"Enter The Ice Knight's Curse",
	"Exchange Cold Ice Fragments",
	"What happened to Jun?",
})
if choice == 0 then
	iceKnightPq.enter(npc, user)
elseif choice == 1 then
	iceKnightPq.exchange(npc, user)
elseif choice == 2 then
	iceKnightPq.explain(npc, user)
end
