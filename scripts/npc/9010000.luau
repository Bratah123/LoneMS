--!strict
-- Maple Administrator, Henesys: String.wz d0, and the story skip talk for a Zero
local zero = require("lib/zero")

if zero.isZero(user) then
	zero.storySkipTalk(user, npc)
else
	npc:sayOk("Hello! Welcome to Maple World!")
end
