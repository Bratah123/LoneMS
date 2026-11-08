--!strict
-- East Sanctum (940001230): Fenelle finds the fallen Kaiser
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

local fenelle = kaiser.npc.fenelle

story.enter(user, field)
if story.firstTime(user, "found") then
	story.begin(user)
	story.talk(user, {
		{ player = true, text = "(My head... I can't... stand...)" },
		{ speaker = fenelle, text = "Are you all right? Hold on, I've got you. This power I felt from the temple... It can't be." },
		{ speaker = fenelle, text = "Rest now. I'll take you to the clinic." },
	})
end
story.moveOn(user, kaiser.field.pantheonClinic)
