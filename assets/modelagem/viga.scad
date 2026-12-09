include <BOSL2/std.scad>

/* [Dimensoes da Viga] */
// Comprimento util da viga sob a base em mm (17 cm)
comprimento_viga = 170;                 // [50:5:500]
// Largura (altura util) da haste em mm (1,5 cm, abaixo da base)
largura_haste = 15;                     // [5:1:100]
// Espessura da chapa de MDF em mm
espessura_mdf = 3;                      // [2:0.5:15]

/* [Dentes Superiores (Encaixe na Base)] */
// Comprimento de cada dente superior em mm
dente_comprimento = 5;                  // [2:0.5:50]
// Espacamento entre dentes superiores em mm
espaco_dente = 5;                       // [2:0.5:50]
// Altura dos dentes que entram na base em mm (igual a espessura do MDF da base)
dente_altura = 3;                       // [1:0.5:15]
// Folga de encaixe nos dentes superiores em mm (0 = medida nominal exata)
folga_encaixe = 0.0;                    // [0:0.05:0.5]

/* [Expansao em L (Encaixe no Chassi da Esteira)] */
// Incluir expansao com dente invertido em L na extremidade sem dente inicial
incluir_encaixe_esteira = true;
// Prolongamento reto da haste antes do dente em L em mm
expansao_reta = 6.5;                    // [0:0.5:50]
// Comprimento horizontal do dente em sentido inverso na ponta em mm
dente_inverso_comprimento = 10;         // [2:0.5:50]
// Projecao vertical para baixo do dente em sentido inverso em mm
dente_inverso_altura = 10;              // [2:0.5:50]

/* [Hidden] */
$fn = 64;
epsilon = 0.01;

passo_dente = dente_comprimento + espaco_dente;
n_dentes = floor((comprimento_viga + epsilon) / passo_dente);

expansao_total = incluir_encaixe_esteira ? (expansao_reta + dente_inverso_comprimento) : 0;
queda_inferior = incluir_encaixe_esteira ? dente_inverso_altura : 0;

comprimento_total = expansao_total + comprimento_viga;
altura_superior = largura_haste + dente_altura;
altura_envelope = queda_inferior + altura_superior;

VIGA_ENVELOPE = [comprimento_total, altura_envelope, espessura_mdf];

echo(str(
    "Viga MDF: comprimento total ", comprimento_total, " mm (",
    comprimento_viga, " mm sob a base + ", expansao_total, " mm expansao L) | ",
    "haste ", largura_haste, " mm + dentes sup. ", dente_altura, " mm (topo ", altura_superior, " mm) | ",
    "dente inverso L: ", incluir_encaixe_esteira ? str(dente_inverso_comprimento, " x ", dente_inverso_altura, " mm (altura na ponta L = ", largura_haste + queda_inferior, " mm)") : "desativado",
    " | espessura ", espessura_mdf, " mm | dentes sup.: ", n_dentes
));

module viga_mdf() {
    difference() {
        // Bloco envolvente unico: X in [0, comprimento_total], Y in [-queda_inferior, altura_superior], Z in [0, espessura_mdf]
        fwd(queda_inferior)
            cuboid(VIGA_ENVELOPE, anchor=BOTTOM+LEFT+FRONT);

        // Recorte inferior sob a haste, preservando apenas o dente invertido em L na ponta esquerda (X in [0, dente_inverso_comprimento])
        larg_corte_inferior = comprimento_total - dente_inverso_comprimento;
        if (incluir_encaixe_esteira && queda_inferior > 0 && larg_corte_inferior > 0) {
            right(dente_inverso_comprimento)
                fwd(queda_inferior + epsilon)
                    down(epsilon)
                        cuboid(
                            [larg_corte_inferior + epsilon, queda_inferior + epsilon, VIGA_ENVELOPE.z + 2 * epsilon],
                            anchor=BOTTOM+LEFT+FRONT
                        );
        }

        // Vao superior inicial na ponta esquerda (expansao + 5 mm iniciais sem dente sob a base)
        fim_vao_inicial = min(comprimento_total + epsilon, expansao_total + espaco_dente + folga_encaixe / 2);
        left(epsilon)
            back(largura_haste)
                down(epsilon)
                    cuboid(
                        [fim_vao_inicial + epsilon, dente_altura + epsilon, VIGA_ENVELOPE.z + 2 * epsilon],
                        anchor=BOTTOM+LEFT+FRONT
                    );

        // Vaos superiores intermediarios entre os 17 dentes (i = 0 .. n_dentes - 2)
        if (n_dentes > 1) {
            for (i = [0 : n_dentes - 2]) {
                x_ini = expansao_total + (i + 1) * passo_dente - folga_encaixe / 2;
                x_fim = expansao_total + (i + 1) * passo_dente + espaco_dente + folga_encaixe / 2;
                right(x_ini)
                    back(largura_haste)
                        down(epsilon)
                            cuboid(
                                [x_fim - x_ini, dente_altura + epsilon, VIGA_ENVELOPE.z + 2 * epsilon],
                                anchor=BOTTOM+LEFT+FRONT
                            );
            }
        }

        // Sobra superior apos o ultimo dente (caso comprimento_viga nao seja multiplo exato do passo)
        x_sobra = expansao_total + n_dentes * passo_dente - folga_encaixe / 2;
        if (x_sobra < comprimento_total) {
            right(x_sobra)
                back(largura_haste)
                    down(epsilon)
                        cuboid(
                            [comprimento_total - x_sobra + epsilon, dente_altura + epsilon, VIGA_ENVELOPE.z + 2 * epsilon],
                            anchor=BOTTOM+LEFT+FRONT
                        );
        }
    }
}

viga_mdf();
