--!strict
-- Kino Konoko (9110002), Mushroom Shrine: the end of 57419 and 57420
local story = require("lib/kanna_story")

if story.serve(npc, user) then
	return
end
npc:sayOk("Welcome to the Mushroom Shrine. Oh! Please don't step on that spot. I just swept it.")
