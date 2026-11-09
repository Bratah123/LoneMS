--!strict
-- Meeting with the Empress (20839) start, Kiku (1102100) in the Test Site (130030106): a Knight-in-Training, off to Ereve
local tutorial = require("lib/cygnus_tutorial")

if not npc:askAccept("#h0#, you're looking tougher. I think I'll let you be a Knight-in-Training.\r\nGo see the Empress at the center of Ereve. Just follow the arrows.") then
	npc:sayOk("Not feeling tough enough? Relax, even the best knights started where you are today. Just work hard, and don't let me catch you slacking off.")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
npc:sayOk("Prove me right, #h0#. The portal on the left side of the forest leads to Ereve.")
