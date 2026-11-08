--!strict
-- Play Magnus Video (940002030): kaiser.avi, then Heliseum
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.enter(user, field)
if story.firstTime(user, "video") then
	story.beginStill(user)
	user:playVideo(story.video)
end
story.moveOn(user, kaiser.field.heliseum)
