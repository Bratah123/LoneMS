--!strict
-- Leafre Secret Storage Room entrance (915020200) onUserEnter: 38053, the Guardioso
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

if not shade.isAdvanced(user) then
	return
end
maple.enterVault(user, field.id)
if user:questState(shade.quest.leafreVault) == shade.kStarted then
	user:speaker(0):sayOk("(The last Secret Storage Room. That must be the Guardioso Phantom spent a ton of money on. He'd be furious if I broke it... I'd better talk to it.)", { playerSpeaks = true })
end
