include <BOSL2/std.scad>

/* [Dimensoes da Base] */
// Largura da base em mm (eixo X - 20 cm)
largura_base = 200;             // [50:5:500]
// Comprimento da base em mm (eixo Y - 17 cm, direcao das vigas)
comprimento_base = 170;         // [50:5:500]
// Espessura da chapa de MDF em mm
espessura_mdf = 3;              // [2:0.5:15]

/* [Dentes e Encaixes] */
// Comprimento de cada dente/rasgo em mm
dente_comprimento = 5;          // [2:0.5:50]
// Espacamento entre dentes em mm
espaco_dente = 5;               // [2:0.5:50]
// Incluir fileira central de rasgos para a viga do meio
incluir_rasgos_centrais = true;
// Folga adicional para encaixe em mm (0 = medida nominal exata)
folga_encaixe = 0.0;            // [0:0.05:0.5]

/* [Hidden] */
$fn = 64;
epsilon = 0.01;

BASE = [largura_base, comprimento_base, espessura_mdf];
passo_dente = dente_comprimento + espaco_dente;
n_entalhes = floor((comprimento_base + epsilon) / passo_dente);

prof_entalhe_lateral = espessura_mdf + folga_encaixe;
larg_rasgo_central = espessura_mdf + folga_encaixe;
comp_rasgo = dente_comprimento + folga_encaixe;

echo(str(
    "Base MDF: ", BASE.x, " x ", BASE.y, " x ", BASE.z, " mm | ",
    "Entalhes por lateral: ", n_entalhes, " (passo ", passo_dente, " mm) | ",
    "Rasgos centrais: ", incluir_rasgos_centrais ? n_entalhes : 0
));

module base_mdf() {
    difference() {
        // Chapa principal centrada em X, partindo de Y=0 e apoiada em Z=0
        cuboid(BASE, anchor=BOTTOM+FRONT);

        for (i = [0 : n_entalhes - 1]) {
            centro_y = i * passo_dente + dente_comprimento / 2;
            y_ini_raw = centro_y - comp_rasgo / 2;
            y_fim_raw = centro_y + comp_rasgo / 2;

            // Estende por epsilon quando o corte coincide com bordas externas em Y
            y_ini = (y_ini_raw <= 0) ? -epsilon : y_ini_raw;
            y_fim = (y_fim_raw >= BASE.y) ? BASE.y + epsilon : y_fim_raw;
            tam_y = y_fim - y_ini;

            // Entalhes nas duas laterais de 170 mm (esquerda e direita)
            xflip_copy()
                right(BASE.x / 2 - prof_entalhe_lateral)
                    back(y_ini)
                        down(epsilon)
                            cuboid(
                                [prof_entalhe_lateral + epsilon, tam_y, BASE.z + 2 * epsilon],
                                anchor=BOTTOM+LEFT+FRONT
                            );

            // Fileira central de rasgos passantes para a 3a viga
            if (incluir_rasgos_centrais) {
                back(y_ini)
                    down(epsilon)
                        cuboid(
                            [larg_rasgo_central, tam_y, BASE.z + 2 * epsilon],
                            anchor=BOTTOM+FRONT
                        );
            }
        }
    }
}

base_mdf();
