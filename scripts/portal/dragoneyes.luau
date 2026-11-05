--!strict
-- Dream Forest (900010200) scr02: the Dragon opens its eyes, then speaks once
local evan = require("lib/evan")

local dragon = user:quest(evan.quest.dreamDragon)
if dragon.state == evan.kNotStarted then
	dragon:setRecord("")
end
evan.dragonVoice(user, "s10", "02")
