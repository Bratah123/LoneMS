--!strict
-- Node 0 of Temple of Time Corridor 2 (927000010): the commander leaves the meeting for home
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.talk(user, {
	{ player = true, text = "(Damien... Mother... Please be safe...)" },
	{ speaker = demon.npc.arkariumSpeaker, text = "You're not even listening. Feh. Say...didn't you once mention that your #rfamily#k lives in the South Region? Heh..." },
})
story.moveOn(user, demon.field.sceneChange0)
