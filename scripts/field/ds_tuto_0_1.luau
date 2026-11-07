--!strict
-- Node 1 of Temple of Time Corridor 1 (927000000): Mastema greets the commander, then the walk goes on
local demon = require("lib/demon")
local story = require("lib/demon_story")

local mastema = demon.npc.mastemaHenchman

story.talk(user, {
	{ speaker = mastema, text = "Commander! Where were you? I thought maybe #p2159309# had actually made a move against you..." },
	{ speaker = mastema, text = "Things are strange around here these days. #p2159309# has it out for you, since you were the one who managed to catch the Goddess of the Temple of Time. He only managed to blind her, but he still thinks he deserves all the credit... Fool." },
})
user:forcedInput("right")
