--!strict
-- The Magician demo field (1020200). The client plays the scene and sends
-- itself back to the Split Road of Destiny (4000026) when it ends
user:setDirectionMode(true)
-- The scene draws its skills to the right of the character
user:setInGameDirectionMode(true)
user:forceFlip("right")
if not user:showReservedEffect("Effect/Direction3.img/magician/Scene1") then
	user:forceFlip("none")
	user:setInGameDirectionMode(false)
	user:setDirectionMode(false)
	user:warp(4000026)
end
