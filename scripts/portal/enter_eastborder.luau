--!strict
-- East Sanctum (400010000), east00: the East Pantheon Border
local pantheon = require("lib/kaiser_pantheon")

local quest = pantheon.quest
for _, step in { quest.shieldPatrol, quest.specterInvasion, quest.shortGoodbye } do
	if user:questState(step) == pantheon.kStarted and not pantheon.isDone(user, step) then
		pantheon.enterInstance(user, step)
	end
end
user:warp(pantheon.field.eastBorder, "west00")
