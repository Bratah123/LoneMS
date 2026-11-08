--!strict
-- Lazuli (2400010), opened by the talk button of Zero's weapon window (CP 539)
-- Offers the next weapon tier once the level allows, keeping or dropping the upgrades

local LAZULI_BASE = 1572000
local LAPIS_BASE = 1562000

local tier = user:zeroWeaponTier()
if tier < 0 then
	npc:sayOk("I can't feel both of us in your hands. Wear Lazuli and Lapis together first.")
	return
end

local nextLevel = user:nextZeroWeaponLevel()
if nextLevel == 0 then
	npc:sayOk(`We are already at our full strength: #b#t{LAZULI_BASE + tier}##k and #b#t{LAPIS_BASE + tier}##k.`)
	return
end
if user.level < nextLevel then
	npc:sayOk(`We can grow stronger when you reach #blevel {nextLevel}#k. Keep fighting, and come talk to me then.`)
	return
end

local nextLazuli = LAZULI_BASE + tier + 1
local nextLapis = LAPIS_BASE + tier + 1
if not npc:askYesNo(`I can feel it... we're ready to awaken into #b#t{nextLazuli}##k and #b#t{nextLapis}##k. Shall we?`) then
	npc:sayOk("Then we'll wait. Talk to me whenever you're ready.")
	return
end

local choice = npc:askMenu("What should we carry over into the new weapons?", {
	"Keep the scrolled stats, potential, bonus potential and every other upgrade",
	"Start the new weapons fresh, without the old upgrades",
})
if choice == 1 and not npc:askYesNo("Every upgrade on the current weapons will be lost. Are you sure?") then
	npc:sayOk("Then we'll wait. Talk to me whenever you're ready.")
	return
end

if not user:upgradeZeroWeapon(choice == 0) then
	npc:sayOk("Something held us back. Make sure both of us are worn and try again.")
	return
end
npc:sayOk(`We've awakened as #b#t{nextLazuli}##k and #b#t{nextLapis}##k. Let's keep growing together.`)
