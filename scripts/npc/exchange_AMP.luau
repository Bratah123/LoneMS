--!strict
-- Levian (2230205), Kritias Marketplace and academy, Npc.wz script exchange_AMP: Anti-magic Stones for Kritias Commemorative Coins
local antiMagicStone = 4009005
local kritiasCoin = 4310092
local coinsPerStone = 3

npc:askMenu("The Anti-magic Stones you bring back from the invasion still hold Magnus's power. I can trade them for something more useful.", {
	`#b#t{kritiasCoin}# x{coinsPerStone}#k`,
})
local held = user:itemCount(antiMagicStone)
if held < 1 then
	npc:sayOk(`You have no #b#t{antiMagicStone}##k. Defend Kritias from the invaders and come back with some.`)
	return
end
local count = npc:askNumber(`Each #b#t{antiMagicStone}##k is worth #b{coinsPerStone} #t{kritiasCoin}##k. How many stones would you like to trade? You have #b{held}#k.`, 1, 1, held)
if count < 1 or count > user:itemCount(antiMagicStone) then
	npc:sayOk(`You do not have that many #b#t{antiMagicStone}##k.`)
	return
end
local coins = coinsPerStone * count
if not user:exchange({ [antiMagicStone] = -count, [kritiasCoin] = coins }) then
	npc:sayOk("Please make some room in your Etc inventory first.")
	return
end
npc:sayOk(`Here are your #b{coins} #t{kritiasCoin}##k. Keilbarren will take them for the #b#t1162018##k.`)
