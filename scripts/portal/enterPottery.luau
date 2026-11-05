--!strict
-- Red-Nose Pirate Den 3 (251010403), portal in00: the Pirate Treasure Vault where the Potter of 22408 is held
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.unbreakablePorcelain) and not user:hasItem(story.item.potter) then
	user:warp(story.field.pirateTreasureVault)
end
user:message("The vault is locked.")
