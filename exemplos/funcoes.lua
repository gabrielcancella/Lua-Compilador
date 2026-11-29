--[[ funcoes, tabelas
     e chamadas ]]
local function fatorial(n)
    if n <= 1 then
        return 1
    end
    return n * fatorial(n - 1)
end

function par(n)
    if n == 0 then return true end
    return impar(n - 1)
end

function impar(n)
    if n == 0 then return false end
    return par(n - 1)
end

local conta = { saldo = 0 }

function conta:depositar(valor)
    self.saldo = self.saldo + valor
end

function soma(...)
    local total = 0
    for _, v in ipairs({ ... }) do
        total = total + v
    end
    return total
end

conta:depositar(50)
print(fatorial(5), par(4), soma(1, 2, 3), #"texto", 0xFF // 2, 1.5e3)

-- erros
function erro(a
    return a + desconhecida
end

print(total)
