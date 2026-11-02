--!strict
-- Mystic Stolen Potion (2431835), Item.wz spec script consume_2431835. A
-- runOnPickup item from Steal (4201004): it is used when picked up and never
-- carried. Restores part of max HP and MP
local restoreRate = 30

user:gainHp(math.floor(user.maxHp * restoreRate / 100))
user:gainMp(math.floor(user.maxMp * restoreRate / 100))
