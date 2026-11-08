--!strict
-- Great Temple Interior (940001000): the Specters are in East Pantheon
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.enter(user, field)
story.teachGigasWave(user)
if story.firstTime(user, "temple") then
	story.begin(user)
	story.think(user, {
		"(The Great Temple is too quiet tonight... Something is wrong out there.)",
		"(Specters! They have crossed into #b#m940001010##k. How did they get past the sanctums?)",
		"As long as I stand as Kaiser, no Specter will set foot in the Great Temple. I will drive them back myself.",
	})
end
story.moveOn(user, kaiser.field.eastPantheon)
