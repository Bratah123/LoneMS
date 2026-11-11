--!strict
-- Some Assembly Required (53243), end script, Bedin (2111008)
local jett = require("lib/jett")

if not jett.isJett(user) then
	return
end
jett.finishAssembly(npc, user, quest)
