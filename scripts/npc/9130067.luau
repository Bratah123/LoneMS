--!strict
-- Francis (9130067), Puppeteer's Hidden Cave: the end of Touch of Chaos (57129)
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("My strings are not for you to pull. Leave.")
