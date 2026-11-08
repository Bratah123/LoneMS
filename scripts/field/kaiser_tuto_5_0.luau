--!strict
-- Heliseum Outskirts (940001150): Magnus shows himself, then his video
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

local magnus = story.npc.magnus

story.enter(user, field)
if story.firstTime(user, "magnus") then
	story.begin(user)
	story.talk(user, {
		{ speaker = magnus, text = "Impressive, Kaiser. Every Specter I sent, you cut down." },
		{ player = true, text = "Magnus! So you are the one who led the Specters into Pantheon. You were born a Nova!" },
		{ speaker = magnus, text = "Nova cast me out. Now Heliseum will be mine." },
		{ player = true, text = "Not while I still stand!" },
	})
end
story.moveOn(user, kaiser.field.magnusVideo)
