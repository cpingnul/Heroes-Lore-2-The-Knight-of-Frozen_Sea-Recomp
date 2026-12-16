// local_net.h — armazém local para a "Rede" do HL2 (Rede/Armazém sem servidor).
//
// O jogo original conecta em 211.239.150.70:30000 para o armazém de itens
// (15 slots) e para a "Rede". A conexão não existe mais, então o cliente
// nunca recebia resposta. Este módulo substitui a camada de transporte
// (af.a/af.a/j.run) por uma implementação local que responde aos mesmos
// comandos e guarda os itens em <rms>/heroes_warehouse.bin.
//
// Código compartilhado (src/midp): vale para Windows, Linux, Android e Switch.
#pragma once

#include <functional>
#include <string>
#include "../vm/vm.h"

namespace hl {
namespace LocalNet {

// Registra os natives de transporte. `reg(chave, função)` é o mesmo registro
// usado por VM::registerMidp.
void registerNatives(const std::function<void(const std::string&, NativeFn)>& reg);

}  // namespace LocalNet
}  // namespace hl
