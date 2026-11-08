--!strict
-- Decades Later (940002040): level 10, job 6100 and the gifts
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

-- How long the Decades Later text stays before the walk
local textMs = 3000

story.enter(user, field)
story.beginStill(user)
if story.firstTime(user, "decadesLater") then
	user:screenEffect(story.decadesLaterText)
	user:delay(textMs)
end
story.awaken(user)
story.moveOn(user, kaiser.field.nearEastSanctum)
