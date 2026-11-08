--!strict
-- West Pantheon Plains (400020100), mid02: the Heliseum Hideout
local pantheon = require("lib/kaiser_pantheon")

local race = pantheon.quest.competingForResources
if user:questState(race) == pantheon.kStarted and user:itemCount(pantheon.item.laloongTail) >= pantheon.laloongTails then
	pantheon.enterInstance(user, race)
end
user:warp(pantheon.field.heliseumHideout, "west00")
