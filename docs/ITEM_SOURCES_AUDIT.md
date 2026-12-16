# Auditoria de fontes de equipamentos (2026-12-11)

Ficha completa dos 58 equipamentos sem fonte (nível, raridade, ATK/DEF,
elemento, habilidade, posto, armadura, refino, atributos aleatórios e preço):
`docs/VIP_ITEMS_DATA.md` e `docs/VIP_ITEMS_DATA.csv`.

Escopo: 398 equipamentos (tipos 0..12 de `/itm`), confrontados com os 102
monstros de `/enm/enm` (todos os slots de drop, tabelas normal e bônus),
`/itm/forshop` (lojas), produtos das 61 receitas de `/itm/23`, comandos de
evento "dar item" (49 seguido de 22) em todos os mapas e equipamentos
iniciais por classe.

Resumo: 112 equipamentos não são dropados por nenhum monstro. Desses,
9 são vendidos em loja, 43 são produtos de receita, 2 vêm de evento/missão
(um deles também é receita) e **58 não têm nenhuma fonte no modo offline**
(listados no final). O caso citado 黑暗杀手的剑 (2/12) não cai de monstro,
mas é vendido na loja por 30.270 gold.

Observação: a auditoria cobre os dados estáticos desta versão single-player.
O armazém/rede original, presentes/eventos online e variantes regionais não
estão representados; itens da lista "sem fonte" podem ter sido distribuídos
por esses meios no jogo original.

装备共 398 件，其中没有怪物掉落的 112 件

=== 商店+配方（8 件）===
双手斧  金属鲁克斧  (type 1 id 3, 需求等级 9, 品质 0)
双手斧  钢铁战斧  (type 1 id 6, 需求等级 20, 品质 0)
剑  骑士剑  (type 2 id 2, 需求等级 7, 品质 0)
装甲  钢链盔甲  (type 6 id 5, 需求等级 9, 品质 0)
装甲  强化皮革盔甲  (type 6 id 8, 需求等级 17, 品质 0)
装甲  铁鳞甲胸甲  (type 6 id 11, 需求等级 20, 品质 0)
鞋子  皮革鞋子  (type 9 id 6, 需求等级 13, 品质 0)
盾牌  皮革盾牌  (type 10 id 2, 需求等级 9, 品质 0)

=== 配方制作（43 件）===
双手大剑  重型刀刃  (type 0 id 16, 需求等级 13, 品质 1)
双手大剑  黑船剑  (type 0 id 20, 需求等级 49, 品质 1)
双手大剑  拉格纳罗克  (type 0 id 31, 需求等级 70, 品质 3)
双手斧  真正的勇敢斧头  (type 1 id 12, 需求等级 46, 品质 0)
双手斧  刽子手斧  (type 1 id 22, 需求等级 35, 品质 2)
剑  巨人的剑  (type 2 id 16, 需求等级 19, 品质 1)
剑  屠杀剑  (type 2 id 22, 需求等级 35, 品质 2)
剑  半月军刀  (type 2 id 23, 需求等级 46, 品质 2)
匕首  混沌匕首  (type 3 id 16, 需求等级 13, 品质 1)
匕首  风之爪  (type 3 id 17, 需求等级 20, 品质 1)
匕首  灵魂匕首  (type 3 id 19, 需求等级 37, 品质 1)
匕首  黑暗的刀  (type 3 id 25, 需求等级 50, 品质 2)
钝器  钢镐  (type 4 id 16, 需求等级 13, 品质 1)
钝器  风之大锤  (type 4 id 17, 需求等级 20, 品质 1)
钝器  臂击锤  (type 4 id 19, 需求等级 37, 品质 1)
钝器  重连枷  (type 4 id 20, 需求等级 49, 品质 1)
钝器  传奇的布拉坦  (type 4 id 26, 需求等级 55, 品质 2)
头盔  硬化皮帽子  (type 5 id 9, 需求等级 9, 品质 1)
头盔  钢铁头盔  (type 5 id 11, 需求等级 20, 品质 1)
头盔  钢面具  (type 5 id 13, 需求等级 32, 品质 1)
头盔  毁灭的面具  (type 5 id 14, 需求等级 51, 品质 1)
装甲  冰鳞甲胸甲  (type 6 id 25, 需求等级 19, 品质 1)
装甲  黑豹皮盔甲  (type 6 id 28, 需求等级 26, 品质 1)
装甲  冰狮子的盔甲  (type 6 id 33, 需求等级 38, 品质 1)
装甲  霜鳞胸甲  (type 6 id 41, 需求等级 37, 品质 2)
装甲  宗教裁判胸甲  (type 6 id 45, 需求等级 53, 品质 2)
装甲  科尔沃斯刺客服  (type 6 id 47, 需求等级 55, 品质 3)
手套  钢链手套  (type 8 id 5, 需求等级 9, 品质 0)
手套  寒风之触  (type 8 id 24, 需求等级 19, 品质 1)
手套  冰鳞手套  (type 8 id 25, 需求等级 19, 品质 1)
手套  黑暗的手  (type 8 id 26, 需求等级 22, 品质 1)
手套  黑铁手套  (type 8 id 29, 需求等级 26, 品质 1)
手套  风狼手套  (type 8 id 31, 需求等级 30, 品质 1)
手套  霜鳞护手  (type 8 id 41, 需求等级 37, 品质 2)
手套  宗教裁判官之手  (type 8 id 45, 需求等级 53, 品质 2)
手套  杀手手套  (type 8 id 47, 需求等级 55, 品质 3)
鞋子  钢链靴子  (type 9 id 5, 需求等级 9, 品质 0)
鞋子  风狼靴子  (type 9 id 31, 需求等级 30, 品质 1)
鞋子  骑兵靴子  (type 9 id 36, 需求等级 48, 品质 1)
鞋子  霜鳞靴子  (type 9 id 41, 需求等级 37, 品质 2)
盾牌  霜鳞盾牌  (type 10 id 19, 需求等级 35, 品质 2)
盾牌  冲击盾  (type 10 id 21, 需求等级 42, 品质 2)
盾牌  骑兵盾牌  (type 10 id 23, 需求等级 55, 品质 2)

=== 商店出售（1 件）===
剑  黑暗杀手的剑  (type 2 id 12, 需求等级 46, 品质 0)

=== 事件/任务（2 件）===
双手大剑  风挥剑  (type 0 id 17, 需求等级 20, 品质 1)
装甲  黑暗胸甲  (type 6 id 26, 需求等级 22, 品质 1)

=== 初始装备（0 件）===

=== 无任何来源（58 件）===
双手大剑  巴斯塔德之翼  (type 0 id 10, 需求等级 38, 品质 0)
双手大剑  风卡普鲁斯  (type 0 id 14, 需求等级 52, 品质 0)
双手大剑  生命盗窃者  (type 0 id 18, 需求等级 26, 品质 1)
双手大剑  碎骨者  (type 0 id 19, 需求等级 37, 品质 1)
双手大剑  歌刃  (type 0 id 22, 需求等级 60, 品质 1)
双手大剑  真正的环刀  (type 0 id 24, 需求等级 42, 品质 2)
双手大剑  埃克斯卡利伯  (type 0 id 26, 需求等级 55, 品质 2)
双手斧  赫尔德斧  (type 1 id 17, 需求等级 31, 品质 1)
双手斧  劈岩斧  (type 1 id 19, 需求等级 44, 品质 1)
双手斧  复仇的劈岩斧  (type 1 id 20, 需求等级 52, 品质 1)
双手斧  恶魔的灵魂  (type 1 id 21, 需求等级 75, 品质 1)
双手斧  深红斧  (type 1 id 23, 需求等级 46, 品质 2)
剑  杀戮之剑  (type 2 id 17, 需求等级 31, 品质 1)
剑  七枝的剑  (type 2 id 19, 需求等级 44, 品质 1)
剑  三波大剑  (type 2 id 20, 需求等级 52, 品质 1)
剑  毁灭者  (type 2 id 21, 需求等级 75, 品质 1)
匕首  杀手的奎德  (type 3 id 12, 需求等级 44, 品质 0)
匕首  静脉切割器  (type 3 id 14, 需求等级 52, 品质 0)
匕首  狼的短刃  (type 3 id 18, 需求等级 26, 品质 1)
匕首  影子杀手  (type 3 id 20, 需求等级 49, 品质 1)
匕首  斩魔弯刀  (type 3 id 21, 需求等级 53, 品质 1)
匕首  龙杀手  (type 3 id 27, 需求等级 63, 品质 2)
钝器  断链锤  (type 4 id 14, 需求等级 52, 品质 0)
钝器  眩晕锤  (type 4 id 18, 需求等级 26, 品质 1)
钝器  暴风锤  (type 4 id 22, 需求等级 60, 品质 1)
钝器  血腥链锤  (type 4 id 24, 需求等级 42, 品质 2)
头盔  回响头环  (type 5 id 12, 需求等级 27, 品质 1)
头盔  疯狂恶魔的面具  (type 5 id 15, 需求等级 54, 品质 1)
头盔  战斗头环  (type 5 id 17, 需求等级 23, 品质 2)
装甲  荆棘胸甲  (type 6 id 27, 需求等级 22, 品质 1)
装甲  古代的盔甲  (type 6 id 30, 需求等级 30, 品质 1)
装甲  冰海盔甲  (type 6 id 32, 需求等级 38, 品质 1)
装甲  圣殿骑士胸甲  (type 6 id 34, 需求等级 44, 品质 1)
装甲  科尔沃斯协会制服  (type 6 id 35, 需求等级 44, 品质 1)
装甲  天使的盔甲  (type 6 id 38, 需求等级 60, 品质 1)
装甲  寒风胸甲  (type 6 id 39, 需求等级 60, 品质 1)
装甲  黑暗深渊胸甲  (type 6 id 40, 需求等级 30, 品质 2)
装甲  狂战士胸甲  (type 6 id 46, 需求等级 47, 品质 3)
手套  古代的手套  (type 8 id 30, 需求等级 30, 品质 1)
手套  圣殿骑士护手  (type 8 id 34, 需求等级 44, 品质 1)
手套  协会成员的手套  (type 8 id 35, 需求等级 44, 品质 1)
手套  天使之触  (type 8 id 38, 需求等级 60, 品质 1)
手套  寒风手套  (type 8 id 39, 需求等级 60, 品质 1)
手套  恐惧之触  (type 8 id 42, 需求等级 37, 品质 2)
手套  灵魂的触摸  (type 8 id 50, 需求等级 73, 品质 3)
鞋子  寒风皮靴子  (type 9 id 24, 需求等级 19, 品质 1)
鞋子  冰鳞靴子  (type 9 id 25, 需求等级 19, 品质 1)
鞋子  古代的鞋子  (type 9 id 30, 需求等级 30, 品质 1)
鞋子  天使的步骤  (type 9 id 38, 需求等级 60, 品质 1)
鞋子  寒风的痕迹  (type 9 id 39, 需求等级 60, 品质 1)
鞋子  恐惧的鞋子  (type 9 id 42, 需求等级 37, 品质 2)
盾牌  冰皮盾  (type 10 id 10, 需求等级 18, 品质 1)
盾牌  荆棘盾牌  (type 10 id 12, 需求等级 27, 品质 1)
盾牌  古代人的盾牌  (type 10 id 13, 需求等级 32, 品质 1)
盾牌  冰海之盾  (type 10 id 15, 需求等级 54, 品质 1)
盾牌  圣殿骑士盾牌  (type 10 id 16, 需求等级 60, 品质 1)
盾牌  黑曜石盾  (type 10 id 17, 需求等级 23, 品质 2)
盾牌  埃癸斯神盾  (type 10 id 27, 需求等级 74, 品质 3)

