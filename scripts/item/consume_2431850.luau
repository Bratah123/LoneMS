--!strict
-- Mystic Stolen Boss Potion (2431850), Item.wz spec script consume_2431850. A
-- runOnPickup item from Steal (4201004) on a boss: full HP and MP, and Weapon
-- ATT +30 for 3 minutes, as Steal's text gives
local weaponAttack = 30
local buffSeconds = 180

user:gainHp(user.maxHp)
user:gainMp(user.maxMp)
user:giveItemBuff(item.id, "indiePad", weaponAttack, buffSeconds)
