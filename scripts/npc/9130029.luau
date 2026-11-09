--!strict
-- Kikkawa Motoharu (9130029), Momijigaoka: the Excellent Harness of Hayato's A Gift from Shingen (57165)
local hayatoAdvancement = require("lib/hayato_advancement")

if hayatoAdvancement.kikkawa(npc, user) then
	return
end
npc:sayOk("I outfit the warriors of the alliance. A samurai is only as good as the armor on his back.")
