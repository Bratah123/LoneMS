--!strict
-- Burke's Message (2430752), Item.wz spec script consume_2430752: read for Suspicious Letter (53249)
local jett = require("lib/jett")

if user:questState(jett.quest.suspiciousLetter) ~= jett.kStarted then
	npc:sayOk("#b(The seal is broken and the letter is blank. There is nothing more to read.)#k", { playerSpeaks = true })
	return
end
jett.readBurkesMessage(user)
