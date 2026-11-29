local nota = 7

if nota >= 6 then
    print("aprovado")
end

if nota >= 6 then
    print("aprovado")
else
    print("reprovado")
end

if nota == 10 then
    print("excelente")
elseif nota >= 6 then
    print("aprovado")
elseif nota >= 4 then
    print("recuperacao")
else
    print("reprovado")
end

if nota < 0 then
    print("invalida")
else
    if nota > 10 then
        print("invalida")
    end
end

-- erros
if nota > 5
    print("sem then")
end

if nota > 5 then
    print("a")
else
    print("b")
elseif nota > 4 then
    print("c")
end

if nota > 8 then
    print("a")
else if nota > 6 then
    print("b")
end
