--!strict
-- Leafre Secret Storage Room entrance (915020200), portal in00: open once the Guardioso let the Shade in
local shade = require("lib/shade")

if not shade.isAdvanced(user) or user:questState(shade.quest.leafreVault) ~= shade.kCompleted then
	user:message("The Guardioso blocks the way into the storage room.")
	return
end
user:warp(shade.field.leafreRoom)
