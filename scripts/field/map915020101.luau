--!strict
-- Ariant Secret Storage Room (915020101) onUserEnter: 38052, the Treasure Chest
local shade = require("lib/shade")

if shade.isAdvanced(user) and user:questState(shade.quest.ariantVault) == shade.kStarted then
	user:message("Look inside the Treasure Chest.")
end
