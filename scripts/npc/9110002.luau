--!strict
-- Kino Konoko (9110002), Mushroom Shrine: the end of 57419 and 57420, the Hayato 57121 and 57122
local hayatoStory = require("lib/hayato_story")
local story = require("lib/kanna_story")

if hayatoStory.npcTalk(npc, user) or story.serve(npc, user) then
	return
end
npc:sayOk("Welcome to the Mushroom Shrine. Oh! Please don't step on that spot. I just swept it.")
