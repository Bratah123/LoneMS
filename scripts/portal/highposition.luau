if user.fieldId == 101020300 and user:quest(24078).state == 1 and not user:hasItem(4032967) then
    if user:exchange({ [4032967] = 1 }) then
        user:message("You collected clean water. Bring it to Astilda in Elluel.")
    else
        user:message("Make room in your Etc inventory for the clean water.")
    end
end
