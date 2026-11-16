--!strict
-- Ariant Secret Storage Room entrance (915020100) onUserEnter: 38052, the locked door
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

if not shade.isAdvanced(user) or user:questState(shade.quest.ariantVault) ~= shade.kStarted then
	return
end
maple.enterVault(user, field.id)
user:speaker(0):sayOk("(Another Secret Storage Room. The lock is still in place, so he hasn't been here yet. Breaking it is the only way in... I hope he won't be too mad.)", { playerSpeaks = true })
