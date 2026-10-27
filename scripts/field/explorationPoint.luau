--!strict
-- Map.wz onUserEnter explorationPoint (town fields such as Henesys)

if user.job == 0 and field.town then
	log(`{user.name} explored {field.name}`)
end
