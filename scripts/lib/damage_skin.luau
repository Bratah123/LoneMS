--!strict
-- The damage skin items (Consume 2431965 to 2433907, spec script consume_<id>): QR 7291 holds the worn skin

local damageSkin = {}

local refusals: { [string]: string } = {
	unchanged = "You are already using this damage skin.",
	zero = "Zero cannot use damage skins.",
	basiceff = "Your current effect hides damage skins, so this one cannot be applied.",
	invalid = "This damage skin cannot be applied.",
}

-- Applies the skin, then spends the item, which a refusal keeps
function damageSkin.use(npc: Npc, user: User, item: Item, skin: number)
	local itemId = item.id
	if not npc:askYesNo(`Apply the #b#t{itemId}##k? It replaces your current damage skin, and the item is used up.`) then
		return
	end
	if not user:hasItem(itemId) then
		return
	end
	local result = user:setDamageSkin(skin)
	if result ~= "changed" then
		npc:sayOk(refusals[result] or refusals.invalid)
		return
	end
	user:removeItem(itemId)
end

-- An item whose skin this client cannot be matched to yet, kept unused
function damageSkin.unavailable(npc: Npc)
	npc:sayOk("This item cannot be used yet. Please keep it.")
end

return damageSkin
