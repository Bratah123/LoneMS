--!strict
-- Heliseum (940001160): the former Kaiser falls
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.enter(user, field)
story.forgetGigasWave(user)
if story.firstTime(user, "fall") then
	story.begin(user)
	story.think(user, {
		"(Ugh... Magnus... I underestimated him.)",
		"(My body will not last much longer. But the Kaiser's power must not end with me.)",
		"(Nova Essence... find the one who will carry you on. Protect Nova... protect Grandis...)",
	})
end
story.moveOn(user, kaiser.field.powerOfMagnus)
