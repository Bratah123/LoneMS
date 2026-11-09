--!strict
-- The Nightmare (913031002), every entry: the dream's Cygnus once per copy until the 20893 kill is counted
local cygnus = require("lib/cygnus_advancement")

local nightmare = user:quest(cygnus.quest.nightmare)
if nightmare.state ~= cygnus.kStarted then
	user:warp(cygnus.field.ereve)
end
if user.instanceId == cygnus.kSharedInstance then
	user:createInstance(cygnus.event.nightmare, cygnus.field.nightmare)
end
if not nightmare:canComplete() and field:mobCount(cygnus.mob.dreamCygnus) == 0 then
	field:spawnMobs(cygnus.mob.dreamCygnus, cygnus.dreamCygnusX, cygnus.dreamCygnusY)
end
