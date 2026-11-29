local i = 0

while i < 10 do
    i = i + 1
    if i == 5 then
        break
    end
end

for n = 1, 10, 2 do
    print(n)
end

local lista = { 10, 20, nome = "lua" }
for chave, valor in pairs(lista) do
    print(chave, valor)
end

repeat
    local fim = i <= 0
    i = i - 1
until fim

-- erros
do
    i = 1
end

while i < 10
    i = i + 1
end

print(n)
break

while i > 0 do
    i = i - 1
