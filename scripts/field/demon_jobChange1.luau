--!strict
-- Node 0 of the 1st job room (931050040): the commander takes the Demon Slayer path, job 3100
local demon = require("lib/demon")
local direction = require("lib/direction")
local story = require("lib/demon_story")

local function thoughts(lines: { string })
	local talk: { story.Line } = {}
	for _, text in lines do
		table.insert(talk, { player = true, text = text })
	end
	story.talk(user, talk)
end

user:forcedInput("none")
thoughts({
	"#bThere's much to consider...",
	"#bBut the fact remains that my strength has not yet fully returned.",
	"#bHow vexing, to have lost the power I wielded against the Black Mage himself.",
	"#bPerhaps it is a sign that I was meant for another path...",
	"#b...Why am I spouting such nonsense?",
	"#bI am #h0#. The Fury that once served the Black Mage now seeks his total destruction.",
})
if story.firstJob(user, user:speaker(demon.npc.ferdi)) then
	thoughts({
		"#bMy strength as a Commander will serve me on my dark quest!",
		"#bI should check my Use tab first by pressing #rI#b.",
	})
end
direction.finish(user)
