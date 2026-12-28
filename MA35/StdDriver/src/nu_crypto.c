/*
 * @copyright (C) 2026 Nuvoton Technology Corp. All rights reserved.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "NuMicro.h"

/** @addtogroup Standard_Driver Standard Driver
  @{
*/

/** @addtogroup CRYPTO_Driver CRYPTO Driver
  @{
*/

/** @addtogroup CRYPTO_EXPORTED_FUNCTIONS CRYPTO Exported Functions
  @{
*/

static inline uint32_t nu_crypto_dma_pa(uintptr_t addr)
{
#if UINTPTR_MAX > 0xFFFFFFFFUL
    if ((addr >= 0xC0000000UL) && (addr <= 0xFFFFFFFFUL))
#else
    if (addr >= 0xC0000000UL)
#endif
    {
        return (uint32_t)(addr - 0x40000000UL);
    }
    return (uint32_t)addr;
}

#define NU_CRYPTO_DMA_PA(x)     nu_crypto_dma_pa((uintptr_t)(x))

#if defined(__aarch64__)
#define NU_CRYPTO_DSB()         __asm__ volatile("dsb sy" ::: "memory")
#else
#define NU_CRYPTO_DSB()         __DSB()
#endif

#define NU_CRYPTO_POLL_TIMEOUT  0x10000000UL

#define ECCOP_POINT_MUL         (0x0U << CRYPTO_ECC_CTL_ECCOP_Pos)
#define ECCOP_MODULE            (0x1U << CRYPTO_ECC_CTL_ECCOP_Pos)
#define ECCOP_POINT_ADD         (0x2U << CRYPTO_ECC_CTL_ECCOP_Pos)
#define ECCOP_POINT_DOUBLE      (0x0U << CRYPTO_ECC_CTL_ECCOP_Pos)

#define MODOP_DIV               (0x0U << CRYPTO_ECC_CTL_MODOP_Pos)
#define MODOP_MUL               (0x1U << CRYPTO_ECC_CTL_MODOP_Pos)
#define MODOP_ADD               (0x2U << CRYPTO_ECC_CTL_MODOP_Pos)
#define MODOP_SUB               (0x3U << CRYPTO_ECC_CTL_MODOP_Pos)

enum
{
    CURVE_GF_P,
    CURVE_GF_2M,
};

typedef struct e_curve_t
{
    E_ECC_CURVE curve_id;
    int         Echar;
    char        Ea[144];
    char        Eb[144];
    char        Px[144];
    char        Py[144];
    int         Epl;
    char        Pp[176];
    int         Eol;
    char        Eorder[176];
    int         key_len;
    int         irreducible_k1;
    int         irreducible_k2;
    int         irreducible_k3;
    int         GF;
} ECC_CURVE;

typedef enum
{
    BUF_NORMAL,
    BUF_CRT,
    BUF_CRTBYPASS,
    BUF_SCAP,
    BUF_CRT_SCAP,
    BUF_CRTBYPASS_SCAP,
    BUF_KS
} E_RSA_BUF_SEL;

static const char s_hex_char_tbl[] = "0123456789abcdef";

static const ECC_CURVE s_Curves[] =
{
    {
        CURVE_P_192,
        48,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFC",
        "64210519e59c80e70fa7e9ab72243049feb8deecc146b9b1",
        "188da80eb03090f67cbf20eb43a18800f4ff0afd82ff1012",
        "07192b95ffc8da78631011ed6b24cdd573f977a11e794811",
        58,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFF",
        58,
        "FFFFFFFFFFFFFFFFFFFFFFFF99DEF836146BC9B1B4D22831",
        192,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_P_224,
        56,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFE",
        "b4050a850c04b3abf54132565044b0b7d7bfd8ba270b39432355ffb4",
        "b70e0cbd6bb4bf7f321390b94a03c1d356c21122343280d6115c1d21",
        "bd376388b5f723fb4c22dfe6cd4375a05a07476444d5819985007e34",
        70,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        70,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFF16A2E0B8F03E13DD29455C5C2A3D",
        224,
        9, 8, 3,
        CURVE_GF_P
    },
    {
        CURVE_P_256,
        64,
        "FFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFC",
        "5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b",
        "6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296",
        "4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5",
        78,
        "FFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF",
        78,
        "FFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551",
        256,
        10, 5, 2,
        CURVE_GF_P
    },
    {
        CURVE_P_384,
        96,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFF0000000000000000FFFFFFFC",
        "b3312fa7e23ee7e4988e056be3f82d19181d9c6efe8141120314088f5013875ac656398d8a2ed19d2a85c8edd3ec2aef",
        "aa87ca22be8b05378eb1c71ef320ad746e1d3b628ba79b9859f741e082542a385502f25dbf55296c3a545e3872760ab7",
        "3617de4a96262c6f5d9e98bf9292dc29f8f41dbd289a147ce9da3113b5f0b8c00a60b1ce1d7e819d7a431d7c90ea0e5f",
        116,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFF0000000000000000FFFFFFFF",
        116,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFC7634D81F4372DDF581A0DB248B0A77AECEC196ACCC52973",
        384,
        12, 3, 2,
        CURVE_GF_P
    },
    {
        CURVE_P_521,
        131,
        "1FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFC",
        "051953eb9618e1c9a1f929a21a0b68540eea2da725b99b315f3b8b489918ef109e156193951ec7e937b1652c0bd3bb1bf073573df883d2c34f1ef451fd46b503f00",
        "0c6858e06b70404e9cd9e3ecb662395b4429c648139053fb521f828af606b4d3dbaa14b5e77efe75928fe1dc127a2ffa8de3348b3c1856a429bf97e7e31c2e5bd66",
        "11839296a789a3bc0045c8a5fb42c7d1bd998f54449579b446817afbd17273e662c97ee72995ef42640c550b9013fad0761353c7086a272c24088be94769fd16650",
        157,
        "1FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF",
        157,
        "1FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFA51868783BF2F966B7FCC0148F709A5D03BB5C9B8899C47AEBB6FB71E91386409",
        521,
        32, 32, 32,
        CURVE_GF_P
    },
    {
        CURVE_B_163,
        41,
        "00000000000000000000000000000000000000001",
        "20a601907b8c953ca1481eb10512f78744a3205fd",
        "3f0eba16286a2d57ea0991168d4994637e8343e36",
        "0d51fbc6c71a0094fa2cdd545b11c5c0c797324f1",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        49,
        "40000000000000000000292FE77E70C12A4234C33",
        163,
        7, 6, 3,
        CURVE_GF_2M
    },
    {
        CURVE_B_233,
        59,
        "00000000000000000000000000000000000000000000000000000000001",
        "066647ede6c332c7f8c0923bb58213b333b20e9ce4281fe115f7d8f90ad",
        "0fac9dfcbac8313bb2139f1bb755fef65bc391f8b36f8f8eb7371fd558b",
        "1006a08a41903350678e58528bebf8a0beff867a7ca36716f7e01f81052",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        70,
        "1000000000000000000000000000013E974E72F8A6922031D2603CFE0D7",
        233,
        74, 74, 74,
        CURVE_GF_2M
    },
    {
        CURVE_B_283,
        71,
        "00000000000000000000000000000000000000000000000000000000000000000000001",
        "27b680ac8b8596da5a4af8a19a0303fca97fd7645309fa2a581485af6263e313b79a2f5",
        "5f939258db7dd90e1934f8c70b0dfec2eed25b8557eac9c80e2e198f8cdbecd86b12053",
        "3676854fe24141cb98fe6d4b20d02b4516ff702350eddb0826779c813f0df45be8112f4",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        85,
        "3FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEF90399660FC938A90165B042A7CEFADB307",
        283,
        12, 7, 5,
        CURVE_GF_2M
    },
    {
        CURVE_B_409,
        103,
        "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001",
        "021a5c2c8ee9feb5c4b9a753b7b476b7fd6422ef1f3dd674761fa99d6ac27c8a9a197b272822f6cd57a55aa4f50ae317b13545f",
        "15d4860d088ddb3496b0c6064756260441cde4af1771d4db01ffe5b34e59703dc255a868a1180515603aeab60794e54bb7996a7",
        "061b1cfab6be5f32bbfa78324ed106a7636b9c5a7bd198d0158aa4f5488d08f38514f1fdf4b4f40d2181b3681c364ba0273c706",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        123,
        "10000000000000000000000000000000000000000000000000001E2AAD6A612F33307BE5FA47C3C9E052F838164CD37D9A21173",
        409,
        87, 87, 87,
        CURVE_GF_2M
    },
    {
        CURVE_B_571,
        143,
        "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001",
        "2f40e7e2221f295de297117b7f3d62f5c6a97ffcb8ceff1cd6ba8ce4a9a18ad84ffabbd8efa59332be7ad6756a66e294afd185a78ff12aa520e4de739baca0c7ffeff7f2955727a",
        "303001d34b856296c16c0d40d3cd7750a93d1d2955fa80aa5f40fc8db7b2abdbde53950f4c0d293cdd711a35b67fb1499ae60038614f1394abfa3b4c850d927e1e7769c8eec2d19",
        "37bf27342da639b6dccfffeb73d69d78c6c27a6009cbbca1980f8533921e8a684423e43bab08a576291af8f461bb2a8b3531d2f0485c19b16e2f1516e23dd3c1a4827af1b8ac15b",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        172,
        "3FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFE661CE18FF55987308059B186823851EC7DD9CA1161DE93D5174D66E8382E9BB2FE84E47",
        571,
        10, 5, 2,
        CURVE_GF_2M
    },
    {
        CURVE_K_163,
        41,
        "00000000000000000000000000000000000000001",
        "00000000000000000000000000000000000000001",
        "2fe13c0537bbc11acaa07d793de4e6d5e5c94eee8",
        "289070fb05d38ff58321f2e800536d538ccdaa3d9",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        49,
        "4000000000000000000020108A2E0CC0D99F8A5EF",
        163,
        7, 6, 3,
        CURVE_GF_2M
    },
    {
        CURVE_K_233,
        59,
        "00000000000000000000000000000000000000000000000000000000000",
        "00000000000000000000000000000000000000000000000000000000001",
        "17232ba853a7e731af129f22ff4149563a419c26bf50a4c9d6eefad6126",
        "1db537dece819b7f70f555a67c427a8cd9bf18aeb9b56e0c11056fae6a3",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        70,
        "8000000000000000000000000000069D5BB915BCD46EFB1AD5F173ABDF",
        233,
        74, 74, 74,
        CURVE_GF_2M
    },
    {
        CURVE_K_283,
        71,
        "00000000000000000000000000000000000000000000000000000000000000000000000",
        "00000000000000000000000000000000000000000000000000000000000000000000001",
        "503213f78ca44883f1a3b8162f188e553cd265f23c1567a16876913b0c2ac2458492836",
        "1ccda380f1c9e318d90f95d07e5426fe87e45c0e8184698e45962364e34116177dd2259",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        85,
        "1FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFE9AE2ED07577265DFF7F94451E061E163C61",
        283,
        12, 7, 5,
        CURVE_GF_2M
    },
    {
        CURVE_K_409,
        103,
        "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
        "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001",
        "060f05f658f49c1ad3ab1890f7184210efd0987e307c84c27accfb8f9f67cc2c460189eb5aaaa62ee222eb1b35540cfe9023746",
        "1e369050b7c4e42acba1dacbf04299c3460782f918ea427e6325165e9ea10e3da5f6c42e9c55215aa9ca27a5863ec48d8e0286b",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        123,
        "7FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFE5F83B2D4EA20400EC4557D5ED3E3E7CA5B4B5C83B8E01E5FCF",
        409,
        87, 87, 87,
        CURVE_GF_2M
    },
    {
        CURVE_K_571,
        143,
        "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
        "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001",
        "26eb7a859923fbc82189631f8103fe4ac9ca2970012d5d46024804801841ca44370958493b205e647da304db4ceb08cbbd1ba39494776fb988b47174dca88c7e2945283a01c8972",
        "349dc807f4fbf374f4aeade3bca95314dd58cec9f307a54ffc61efc006d8a2c9d4979c0ac44aea74fbebbb9f772aedcb620b01a7ba7af1b320430c8591984f601cd4c143ef1c7a3",
        68,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001",
        172,
        "20000000000000000000000000000000000000000000000000000000000000000000000131850E1F19A63E4B391A8DB917F4138B630D84BE5D639381E91DEB45CFE778F637C1001",
        571,
        10, 5, 2,
        CURVE_GF_2M
    },
    {
        CURVE_KO_192,
        48,
        "00000000000000000000000000000000000000000",
        "00000000000000000000000000000000000000003",
        "DB4FF10EC057E9AE26B07D0280B7F4341DA5D1B1EAE06C7D",
        "9B2F2F6D9C5628A7844163D015BE86344082AA88D95E2F9D",
        58,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFEE37",
        58,
        "FFFFFFFFFFFFFFFFFFFFFFFE26F2FC170F69466A74DEFD8D",
        192,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_KO_224,
        56,
        "00000000000000000000000000000000000000000000000000000000",
        "00000000000000000000000000000000000000000000000000000005",
        "A1455B334DF099DF30FC28A169A467E9E47075A90F7E650EB6B7A45C",
        "7E089FED7FBA344282CAFBD6F7E319F7C0B0BD59E2CA4BDB556D61A5",
        70,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFE56D",
        70,
        "0000000000000000000000000001DCE8D2EC6184CAF0A971769FB1F7",
        224,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_KO_256,
        64,
        "0000000000000000000000000000000000000000000000000000000000000000",
        "0000000000000000000000000000000000000000000000000000000000000007",
        "79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798",
        "483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8",
        78,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFC2F",
        78,
        "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141",
        256,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_BP_256,
        64,
        "7D5A0975FC2C3057EEF67530417AFFE7FB8055C126DC5C6CE94A4B44F330B5D9",
        "26DC5C6CE94A4B44F330B5D9BBD77CBF958416295CF7E1CE6BCCDC18FF8C07B6",
        "8BD2AEB9CB7E57CB2C4B482FFC81B7AFB9DE27E1E3BD23C23A4453BD9ACE3262",
        "547EF835C3DAC4FD97F8461A14611DC9C27745132DED8E545C1D54C72F046997",
        78,
        "A9FB57DBA1EEA9BC3E660A909D838D726E3BF623D52620282013481D1F6E5377",
        78,
        "A9FB57DBA1EEA9BC3E660A909D838D718C397AA3B561A6F7901E0E82974856A7",
        256,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_BP_384,
        96,
        "7BC382C63D8C150C3C72080ACE05AFA0C2BEA28E4FB22787139165EFBA91F90F8AA5814A503AD4EB04A8C7DD22CE2826",
        "04A8C7DD22CE28268B39B55416F0447C2FB77DE107DCD2A62E880EA53EEB62D57CB4390295DBC9943AB78696FA504C11",
        "1D1C64F068CF45FFA2A63A81B7C13F6B8847A3E77EF14FE3DB7FCAFE0CBD10E8E826E03436D646AAEF87B2E247D4AF1E",
        "8ABE1D7520F9C2A45CB1EB8E95CFD55262B70B29FEEC5864E19C054FF99129280E4646217791811142820341263C5315",
        116,
        "8CB91E82A3386D280F5D6F7E50E641DF152F7109ED5456B412B1DA197FB71123ACD3A729901D1A71874700133107EC53",
        116,
        "8CB91E82A3386D280F5D6F7E50E641DF152F7109ED5456B31F166E6CAC0425A7CF3AB6AF6B7FC3103B883202E9046565",
        384,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_BP_512,
        128,
        "7830A3318B603B89E2327145AC234CC594CBDD8D3DF91610A83441CAEA9863BC2DED5D5AA8253AA10A2EF1C98B9AC8B57F1117A72BF2C7B9E7C1AC4D77FC94CA",
        "3DF91610A83441CAEA9863BC2DED5D5AA8253AA10A2EF1C98B9AC8B57F1117A72BF2C7B9E7C1AC4D77FC94CADC083E67984050B75EBAE5DD2809BD638016F723",
        "81AEE4BDD82ED9645A21322E9C4C6A9385ED9F70B5D916C1B43B62EEF4D0098EFF3B1F78E2D0D48D50D1687B93B97D5F7C6D5047406A5E688B352209BCB9F822",
        "7DDE385D566332ECC0EABFA9CF7822FDF209F70024A57B1AA000C55B881F8111B2DCDE494A5F485E5BCA4BD88A2763AED1CA2B2FA8F0540678CD1E0F3AD80892",
        156,
        "AADD9DB8DBE9C48B3FD4E6AE33C9FC07CB308DB3B3C9D20ED6639CCA703308717D4D9B009BC66842AECDA12AE6A380E62881FF2F2D82C68528AA6056583A48F3",
        156,
        "AADD9DB8DBE9C48B3FD4E6AE33C9FC07CB308DB3B3C9D20ED6639CCA70330870553E5C414CA92619418661197FAC10471DB1D381085DDADDB58796829CA90069",
        512,
        7, 2, 1,
        CURVE_GF_P
    },
    {
        CURVE_SM2_256,
        64,
        "FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF00000000FFFFFFFFFFFFFFFC",
        "28E9FA9E9D9F5E344D5A9E4BCF6509A7F39789F515AB8F92DDBCBD414D940E93",
        "32C4AE2C1F1981195F9904466A39C9948FE30BBFF2660BE1715A4589334C74C7",
        "BC3736A2F4F6779C59BDCEE36B692153D0A9877CC62A474002DF32E52139F0A0",
        78,
        "FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF00000000FFFFFFFFFFFFFFFF",
        78,
        "FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D54123",
        256,
        10, 5, 2,
        CURVE_GF_P
    },
    {
        CURVE_25519,
        64,
        "0000000000000000000000000000000000000000000000000000000000076D06",
        "0000000000000000000000000000000000000000000000000000000000000001",
        "0000000000000000000000000000000000000000000000000000000000000009",
        "20ae19a1b8a086b4e01edd2c7748d14c923d4d7e6d7c61b229e9c5a27eced3d9",
        78,
        "7FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFED",
        78,
        "1000000000000000000000000000000014def9dea2f79cd65812631a5cf5d3ed",
        255,
        10, 5, 2,
        CURVE_GF_P
    },
};

static void *s_pRSABuf = NULL;
static uint32_t s_u32RsaOpMode = 0;

void PRNG_Open(CRYPTO_T *crypto, uint32_t u32KeySize, uint32_t u32SeedReload, uint32_t u32Seed)
{
    uint32_t u32SeedSrc = 0UL;

    if (u32SeedReload)
    {
        crypto->PRNG_SEED = u32Seed;
        if (u32Seed != 0U)
        {
            u32SeedSrc = PRNG_CTL_SEEDSRC_SEEDREG;
        }
    }

    crypto->PRNG_CTL = (u32KeySize << CRYPTO_PRNG_CTL_KEYSZ_Pos) |
                       u32SeedSrc |
                       (u32SeedReload << CRYPTO_PRNG_CTL_SEEDRLD_Pos);
}

void PRNG_Config(CRYPTO_T *crypto, uint32_t u32KeySize, uint32_t u32SeedReload, uint32_t u32Seed)
{
    PRNG_Open(crypto, u32KeySize, u32SeedReload, u32Seed);
    (void)PRNG_Start(crypto);
}

void PRNG_Trigger(CRYPTO_T *crypto)
{
    crypto->PRNG_CTL |= CRYPTO_PRNG_CTL_START_Msk;
}

int PRNG_Start(CRYPTO_T *crypto)
{
    uint32_t u32TimeOutCnt = NU_CRYPTO_POLL_TIMEOUT;

    crypto->PRNG_CTL |= CRYPTO_PRNG_CTL_START_Msk;

    while (crypto->PRNG_CTL & CRYPTO_PRNG_CTL_BUSY_Msk)
    {
        if (--u32TimeOutCnt == 0U)
        {
            return -1;
        }
    }

    crypto->PRNG_CTL &= ~CRYPTO_PRNG_CTL_SEEDRLD_Msk;
    return 0;
}

int PRNG_ReSeed(CRYPTO_T *crypto, uint32_t u32Seed)
{
    uint32_t u32TimeOutCnt = NU_CRYPTO_POLL_TIMEOUT;

    crypto->PRNG_SEED = u32Seed;
    crypto->PRNG_CTL |= PRNG_CTL_SEEDSRC_SEEDREG | CRYPTO_PRNG_CTL_SEEDRLD_Msk | CRYPTO_PRNG_CTL_START_Msk;

    while (crypto->PRNG_CTL & CRYPTO_PRNG_CTL_BUSY_Msk)
    {
        if (--u32TimeOutCnt == 0U)
        {
            return -1;
        }
    }

    crypto->PRNG_CTL &= ~CRYPTO_PRNG_CTL_SEEDRLD_Msk;
    return 0;
}

void PRNG_Read(CRYPTO_T *crypto, uint32_t u32RandKey[])
{
    static const uint32_t au32WcntTbl[7] = {4U, 6U, 6U, 7U, 8U, 8U, 8U};
    uint32_t i, wcnt;

    wcnt = (crypto->PRNG_CTL & CRYPTO_PRNG_CTL_KEYSZ_Msk) >> CRYPTO_PRNG_CTL_KEYSZ_Pos;
    if (wcnt > 6U)
    {
        return;
    }

    wcnt = au32WcntTbl[wcnt];
    for (i = 0U; i < wcnt; i++)
    {
        u32RandKey[i] = crypto->PRNG_KEY[i];
    }

    crypto->PRNG_CTL &= ~CRYPTO_PRNG_CTL_SEEDRLD_Msk;
}

void AES_Open(CRYPTO_T *crypto, uint32_t u32EncDec, uint32_t u32OpMode,
              uint32_t u32KeySize, uint32_t u32SwapType)
{
    crypto->AES_CTL = (u32EncDec << CRYPTO_AES_CTL_ENCRYPTO_Pos) |
                      (u32OpMode << CRYPTO_AES_CTL_OPMODE_Pos) |
                      (u32KeySize << CRYPTO_AES_CTL_KEYSZ_Pos) |
                      (u32SwapType << CRYPTO_AES_CTL_OUTSWAP_Pos);
}

int AES_Start(CRYPTO_T *crypto, int is_sm4, uint32_t u32DMAMode)
{
    if (is_sm4)
    {
        crypto->AES_CTL |= CRYPTO_AES_CTL_SM4EN_Msk;
    }

    crypto->AES_CTL |= (CRYPTO_AES_CTL_START_Msk | (u32DMAMode << CRYPTO_AES_CTL_DMALAST_Pos));
    return 0;
}

int AES_Start_KS(CRYPTO_T *crypto, uint32_t u32DMAMode, int ksel, int knum)
{
    if (ksel == 0)
    {
        crypto->AES_KSCTL = CRYPTO_AES_KSCTL_RSRC_Msk | (uint32_t)knum;
    }
    else
    {
        crypto->AES_KSCTL = (2UL << CRYPTO_AES_KSCTL_RSSRC_Pos) | CRYPTO_AES_KSCTL_RSRC_Msk | (uint32_t)knum;
    }

    NU_CRYPTO_DSB();
    crypto->AES_CTL |= (CRYPTO_AES_CTL_START_Msk | (u32DMAMode << CRYPTO_AES_CTL_DMALAST_Pos));
    return 0;
}

void AES_SetKey(CRYPTO_T *crypto, uint32_t au32Keys[], uint32_t u32KeySize)
{
    uint32_t i, wcnt;

    wcnt = 4U + u32KeySize * 2U;
    for (i = 0U; i < wcnt; i++)
    {
        crypto->AES_KEY[i] = au32Keys[i];
    }
}

void AES_SetInitVect(CRYPTO_T *crypto, uint32_t au32IV[])
{
    uint32_t i;

    for (i = 0U; i < 4U; i++)
    {
        crypto->AES_IV[i] = au32IV[i];
    }
}

void AES_SetDMATransfer(CRYPTO_T *crypto, uint32_t u32FBIAddr, uint32_t u32FBOAddr,
                        uint32_t u32SrcAddr, uint32_t u32DstAddr, uint32_t u32TransCnt)
{
    crypto->AES_FBADDR = 0U;
    if (u32FBIAddr != 0U)
    {
        crypto->AES_CTL |= CRYPTO_AES_CTL_FBIN_Msk;
        crypto->AES_FBADDR = NU_CRYPTO_DMA_PA(u32FBIAddr);
    }
    if (u32FBOAddr != 0U)
    {
        crypto->AES_CTL |= CRYPTO_AES_CTL_FBOUT_Msk;
        crypto->AES_FBADDR = NU_CRYPTO_DMA_PA(u32FBOAddr);
    }
    crypto->AES_SADDR = NU_CRYPTO_DMA_PA(u32SrcAddr);
    crypto->AES_DADDR = NU_CRYPTO_DMA_PA(u32DstAddr);
    crypto->AES_CNT = u32TransCnt;
}

void AES_SetGCMCount(CRYPTO_T *crypto, uint64_t u64IVCnt, uint64_t u64ACnt, uint64_t u64PCnt)
{
    crypto->AES_GCM_IVCNT[0] = (uint32_t)(u64IVCnt & 0xFFFFFFFFULL);
    crypto->AES_GCM_IVCNT[1] = (uint32_t)((u64IVCnt >> 32) & 0x1FFFFFFFULL);
    crypto->AES_GCM_ACNT[0]  = (uint32_t)(u64ACnt & 0xFFFFFFFFULL);
    crypto->AES_GCM_ACNT[1]  = (uint32_t)((u64ACnt >> 32) & 0x1FFFFFFFULL);
    crypto->AES_GCM_PCNT[0]  = (uint32_t)(u64PCnt & 0xFFFFFFFFULL);
    crypto->AES_GCM_PCNT[1]  = (uint32_t)((u64PCnt >> 32) & 0x1FFFFFFFULL);
}

void SHA_Open(CRYPTO_T *crypto, uint32_t u32OpMode, uint32_t u32SwapType, uint32_t hmac_key_len)
{
    crypto->HMAC_CTL = (u32OpMode << CRYPTO_HMAC_CTL_OPMODE_Pos) |
                       (u32SwapType << CRYPTO_HMAC_CTL_OUTSWAP_Pos);

    if (hmac_key_len != 0U)
    {
        crypto->HMAC_KEYCNT = hmac_key_len;
        crypto->HMAC_CTL |= (1UL << 11);
    }
}

int SHA_Start(CRYPTO_T *crypto, uint32_t u32DMAMode)
{
    crypto->HMAC_CTL &= ~(0x7UL << CRYPTO_HMAC_CTL_DMALAST_Pos);
    crypto->HMAC_CTL |= CRYPTO_HMAC_CTL_START_Msk | (u32DMAMode << CRYPTO_HMAC_CTL_DMALAST_Pos);
    return 0;
}

void SHA_SetDMATransfer(CRYPTO_T *crypto, uint32_t u32SrcAddr, uint32_t u32TransCnt)
{
    crypto->HMAC_SADDR = NU_CRYPTO_DMA_PA(u32SrcAddr);
    crypto->HMAC_DMACNT = u32TransCnt;
}

void SHA_Read(CRYPTO_T *crypto, uint32_t u32Digest[])
{
    uint32_t i, wcnt;

    i = (crypto->HMAC_CTL & CRYPTO_HMAC_CTL_OPMODE_Msk) >> CRYPTO_HMAC_CTL_OPMODE_Pos;
    if (i == SHA_MODE_SHA1)
    {
        wcnt = 5U;
    }
    else if (i == SHA_MODE_SHA224)
    {
        wcnt = 7U;
    }
    else if (i == SHA_MODE_SHA256)
    {
        wcnt = 8U;
    }
    else if (i == SHA_MODE_SHA384)
    {
        wcnt = 12U;
    }
    else
    {
        wcnt = 16U;
    }

    for (i = 0U; i < wcnt; i++)
    {
        u32Digest[i] = crypto->HMAC_DGST[i];
    }
}

static char ch2hex(char ch)
{
    if (ch <= '9')
    {
        return (char)(ch - '0');
    }
    else if ((ch <= 'z') && (ch >= 'a'))
    {
        return (char)(ch - 'a' + 10);
    }
    else
    {
        return (char)(ch - 'A' + 10);
    }
}

static int crypto_strlen(const char *str)
{
    int len = 0;

    if (str == NULL)
    {
        return 0;
    }

    while (*str != '\0')
    {
        str++;
        len++;
        if (len > 1024)
        {
            break;
        }
    }

    return len;
}

static char get_nth_nibble_char(uint32_t val32, uint32_t idx)
{
    return s_hex_char_tbl[(val32 >> (idx * 4U)) & 0xFU];
}

void Hex2Reg(char input[], uint32_t volatile reg[])
{
    char hex;
    int si, ri;
    uint32_t i, val32;

    si = crypto_strlen(input) - 1;
    ri = 0;

    while (si >= 0)
    {
        val32 = 0U;
        for (i = 0U; (i < 8U) && (si >= 0); i++)
        {
            hex = ch2hex(input[si]);
            val32 |= (uint32_t)((uint8_t)hex) << (i * 4U);
            si--;
        }
        reg[ri++] = val32;
    }
}

void Hex2RegEx(char input[], uint32_t volatile reg[], int shift)
{
    uint32_t hex, carry;
    int si, ri;
    uint32_t i, val32;

    si = crypto_strlen(input) - 1;
    ri = 0;
    carry = 0U;

    while (si >= 0)
    {
        val32 = 0U;
        for (i = 0U; (i < 8U) && (si >= 0); i++)
        {
            hex = (uint32_t)((uint8_t)ch2hex(input[si]));
            hex <<= shift;

            val32 |= ((hex & 0xFU) | carry) << (i * 4U);
            carry = (hex >> 4U) & 0xFU;
            si--;
        }
        reg[ri++] = val32;
    }
    if (carry != 0U)
    {
        reg[ri] = carry;
    }
}

void Reg2Hex(int count, uint32_t volatile reg[], char output[])
{
    int idx, ri;
    uint32_t i;

    output[count] = 0;
    idx = count - 1;

    for (ri = 0; idx >= 0; ri++)
    {
        for (i = 0U; (i < 8U) && (idx >= 0); i++)
        {
            output[idx] = get_nth_nibble_char(reg[ri], i);
            idx--;
        }
    }
}

static const ECC_CURVE *get_curve(E_ECC_CURVE ecc_curve)
{
    size_t i;

    for (i = 0U; i < (sizeof(s_Curves) / sizeof(s_Curves[0])); i++)
    {
        if (ecc_curve == s_Curves[i].curve_id)
        {
            return &s_Curves[i];
        }
    }
    return NULL;
}

static int ecc_wait_complete(CRYPTO_T *crypto)
{
    uint32_t u32TimeOutCnt = NU_CRYPTO_POLL_TIMEOUT;

    while (crypto->ECC_STS & CRYPTO_ECC_STS_BUSY_Msk)
    {
        if (--u32TimeOutCnt == 0U)
        {
            return -1;
        }
    }

    if (crypto->INTSTS & CRYPTO_INTSTS_ECCEIF_Msk)
    {
        ECC_CLR_INT_FLAG(crypto);
        return -1;
    }

    ECC_CLR_INT_FLAG(crypto);
    return 0;
}

static int ecc_init_curve(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, const ECC_CURVE **ppCurve)
{
    const ECC_CURVE *pCurve = get_curve(ecc_curve);
    int i;

    if (pCurve == NULL)
    {
        if (ppCurve != NULL)
        {
            *ppCurve = NULL;
        }
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_A[i]  = 0U;
        crypto->ECC_B[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_X2[i] = 0U;
        crypto->ECC_Y2[i] = 0U;
        crypto->ECC_N[i]  = 0U;
    }

    Hex2Reg((char *)pCurve->Ea, crypto->ECC_A);
    Hex2Reg((char *)pCurve->Eb, crypto->ECC_B);
    Hex2Reg((char *)pCurve->Px, crypto->ECC_X1);
    Hex2Reg((char *)pCurve->Py, crypto->ECC_Y1);

    if (pCurve->GF == (int)CURVE_GF_2M)
    {
        crypto->ECC_N[0] = 0x1U;
        crypto->ECC_N[pCurve->key_len / 32] |= (1U << (pCurve->key_len % 32));
        crypto->ECC_N[pCurve->irreducible_k1 / 32] |= (1U << (pCurve->irreducible_k1 % 32));
        crypto->ECC_N[pCurve->irreducible_k2 / 32] |= (1U << (pCurve->irreducible_k2 % 32));
        crypto->ECC_N[pCurve->irreducible_k3 / 32] |= (1U << (pCurve->irreducible_k3 % 32));
    }
    else
    {
        Hex2Reg((char *)pCurve->Pp, crypto->ECC_N);
    }

    if (ppCurve != NULL)
    {
        *ppCurve = pCurve;
    }
    return 0;
}

static int get_nibble_value(char c)
{
    if ((c >= '0') && (c <= '9'))
    {
        return c - '0';
    }
    if ((c >= 'a') && (c <= 'f'))
    {
        return c - 'a' + 10;
    }
    if ((c >= 'A') && (c <= 'F'))
    {
        return c - 'A' + 10;
    }
    return (int)c;
}

static int ecc_strcmp(const char *s1, const char *s2)
{
    char c1, c2;

    while (*s1 == '0')
    {
        s1++;
    }
    while (*s2 == '0')
    {
        s2++;
    }

    for (; (*s1 != '\0') || (*s2 != '\0'); s1++, s2++)
    {
        c1 = ((*s1 >= 'A') && (*s1 <= 'Z')) ? (char)(*s1 + 32) : *s1;
        c2 = ((*s2 >= 'A') && (*s2 <= 'Z')) ? (char)(*s2 + 32) : *s2;
        if (c1 != c2)
        {
            return 1;
        }
    }
    return 0;
}

static int run_ecc_codec(CRYPTO_T *crypto, const ECC_CURVE *pCurve, uint32_t mode, int enable_scap)
{
    if ((mode & CRYPTO_ECC_CTL_ECCOP_Msk) == ECCOP_MODULE)
    {
        crypto->ECC_CTL = CRYPTO_ECC_CTL_FSEL_Msk;
    }
    else if (pCurve->GF == (int)CURVE_GF_2M)
    {
        crypto->ECC_CTL = 0U;
    }
    else
    {
        crypto->ECC_CTL = CRYPTO_ECC_CTL_FSEL_Msk;
    }

    if (enable_scap)
    {
        crypto->ECC_CTL |= CRYPTO_ECC_CTL_SCAP_Msk | CRYPTO_ECC_CTL_ASCAP_Msk;
    }

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) | mode | CRYPTO_ECC_CTL_START_Msk;

    return ecc_wait_complete(crypto);
}

int ECC_IsPrivateKeyValid(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char private_k[])
{
    const ECC_CURVE *pCurve;
    int klen, olen, i;
    int non_zero = 0;

    (void)crypto;

    pCurve = get_curve(ecc_curve);
    if ((pCurve == NULL) || (private_k == NULL))
    {
        return -1;
    }

    while (*private_k == '0')
    {
        private_k++;
    }

    klen = crypto_strlen(private_k);
    for (i = 0; i < klen; i++)
    {
        if (get_nibble_value(private_k[i]) != 0)
        {
            non_zero = 1;
            break;
        }
    }
    if (!non_zero)
    {
        return 0;
    }

    const char *order = pCurve->Eorder;
    while (*order == '0')
    {
        order++;
    }
    olen = crypto_strlen(order);

    if (klen < olen)
    {
        return 1;
    }
    if (klen > olen)
    {
        return 0;
    }

    for (i = 0; i < klen; i++)
    {
        int kv = get_nibble_value(private_k[i]);
        int ov = get_nibble_value(order[i]);
        if (kv < ov)
        {
            return 1;
        }
        if (kv > ov)
        {
            return 0;
        }
    }

    return 0;
}

int ECC_GeneratePublicKey(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char *private_k, char public_k1[], char public_k2[])
{
    const ECC_CURVE *pCurve = NULL;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i] = 0U;
        crypto->ECC_X2[i] = 0U;
    }
    Hex2Reg(private_k, crypto->ECC_K);
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    crypto->ECC_CTL = (pCurve->GF == (int)CURVE_GF_2M) ? 0U : CRYPTO_ECC_CTL_FSEL_Msk;

    if (ecc_curve == CURVE_25519)
    {
        crypto->ECC_CTL |= CRYPTO_ECC_CTL_SCAP_Msk | CRYPTO_ECC_CTL_CSEL_Msk;
    }

    crypto->ECC_CTL |= CRYPTO_ECC_CTL_SCAP_Msk | CRYPTO_ECC_CTL_ASCAP_Msk;

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) |
                       ECCOP_POINT_MUL | CRYPTO_ECC_CTL_PFA2C_Msk | CRYPTO_ECC_CTL_START_Msk;

    if (ecc_wait_complete(crypto) != 0)
    {
        return -1;
    }

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, public_k1);
    Reg2Hex(pCurve->Echar, crypto->ECC_Y1, public_k2);
    return 0;
}

int ECC_GeneratePublicKey_KS(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, int k_ksnum, int is_ecdh, char public_k1[], char public_k2[])
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t ksctl;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i] = 0U;
        crypto->ECC_X2[i] = 0U;
    }

    if (k_ksnum >= 0x80)
    {
        ksctl = (0x2U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) | CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)(k_ksnum - 0x80);
    }
    else
    {
        ksctl = (0x0U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) | CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)k_ksnum;
    }
    if (is_ecdh)
    {
        ksctl |= CRYPTO_ECC_KSCTL_ECDH_Msk;
    }
    crypto->ECC_KSCTL = ksctl;

    crypto->ECC_CTL = (pCurve->GF == (int)CURVE_GF_2M) ? 0U : CRYPTO_ECC_CTL_FSEL_Msk;
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) |
                       ECCOP_POINT_MUL | CRYPTO_ECC_CTL_START_Msk;

    if (ecc_wait_complete(crypto) != 0)
    {
        crypto->ECC_KSCTL = 0U;
        return -1;
    }

    crypto->ECC_KSCTL = 0U;
    Reg2Hex(pCurve->Echar, crypto->ECC_X1, public_k1);
    Reg2Hex(pCurve->Echar, crypto->ECC_Y1, public_k2);
    return 0;
}

int ECC_Mutiply(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char x1[], char y1[], char *k, char x2[], char y2[])
{
    const ECC_CURVE *pCurve = NULL;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_K[i]  = 0U;
    }
    Hex2Reg(x1, crypto->ECC_X1);
    Hex2Reg(y1, crypto->ECC_Y1);
    Hex2Reg(k, crypto->ECC_K);

    crypto->ECC_CTL = (pCurve->GF == (int)CURVE_GF_2M) ? 0U : CRYPTO_ECC_CTL_FSEL_Msk;

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) |
                       ECCOP_POINT_MUL | CRYPTO_ECC_CTL_START_Msk;

    if (ecc_wait_complete(crypto) != 0)
    {
        return -1;
    }

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, x2);
    Reg2Hex(pCurve->Echar, crypto->ECC_Y1, y2);
    return 0;
}

int ECC_Mutiply_KS(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, int x1_ksnum, char x1[], int y1_ksnum, char y1[],
                   int k_ksnum, char *k, char x2[], char y2[])
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t ecc_ksxy = 0U;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_K[i]  = 0U;
    }

    if (x1_ksnum >= 0x80)
    {
        ecc_ksxy |= (2U << CRYPTO_ECC_KSXY_RSSRCX_Pos) | CRYPTO_ECC_KSXY_RSRCXY_Msk | (uint32_t)(x1_ksnum - 0x80);
    }
    else if (x1_ksnum >= 0)
    {
        ecc_ksxy |= (0U << CRYPTO_ECC_KSXY_RSSRCX_Pos) | CRYPTO_ECC_KSXY_RSRCXY_Msk | (uint32_t)x1_ksnum;
    }
    else
    {
        Hex2Reg(x1, crypto->ECC_X1);
    }

    if (y1_ksnum >= 0x80)
    {
        ecc_ksxy |= (2U << CRYPTO_ECC_KSXY_RSSRCY_Pos) | CRYPTO_ECC_KSXY_RSRCXY_Msk |
                    (((uint32_t)(y1_ksnum - 0x80)) << CRYPTO_ECC_KSXY_NUMY_Pos);
    }
    else if (y1_ksnum >= 0)
    {
        ecc_ksxy |= (0U << CRYPTO_ECC_KSXY_RSSRCY_Pos) | CRYPTO_ECC_KSXY_RSRCXY_Msk |
                    (((uint32_t)y1_ksnum) << CRYPTO_ECC_KSXY_NUMY_Pos);
    }
    else
    {
        Hex2Reg(y1, crypto->ECC_Y1);
    }
    crypto->ECC_KSXY = ecc_ksxy;

    if (k_ksnum >= 0x80)
    {
        crypto->ECC_KSCTL = (2U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) |
                            CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)(k_ksnum - 0x80);
    }
    else if (k_ksnum >= 0)
    {
        crypto->ECC_KSCTL = (0U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) |
                            CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)k_ksnum;
    }
    else
    {
        Hex2Reg(k, crypto->ECC_K);
    }

    crypto->ECC_CTL = (pCurve->GF == (int)CURVE_GF_2M) ? 0U : CRYPTO_ECC_CTL_FSEL_Msk;

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) |
                       ECCOP_POINT_MUL | CRYPTO_ECC_CTL_START_Msk;

    if (ecc_wait_complete(crypto) != 0)
    {
        crypto->ECC_KSCTL = 0U;
        crypto->ECC_KSXY  = 0U;
        return -1;
    }

    crypto->ECC_KSCTL = 0U;
    crypto->ECC_KSXY  = 0U;

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, x2);
    Reg2Hex(pCurve->Echar, crypto->ECC_Y1, y2);
    return 0;
}

int ECC_GenerateSecretZ(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char *private_k, char public_k1[], char public_k2[], char secret_z[])
{
    const ECC_CURVE *pCurve = NULL;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_X2[i] = 0U;
    }

    if ((ecc_curve == CURVE_B_163) || (ecc_curve == CURVE_B_233) || (ecc_curve == CURVE_B_283) ||
        (ecc_curve == CURVE_B_409) || (ecc_curve == CURVE_B_571) || (ecc_curve == CURVE_K_163))
    {
        Hex2RegEx(private_k, crypto->ECC_K, 1);
    }
    else if ((ecc_curve == CURVE_K_233) || (ecc_curve == CURVE_K_283) ||
             (ecc_curve == CURVE_K_409) || (ecc_curve == CURVE_K_571))
    {
        Hex2RegEx(private_k, crypto->ECC_K, 2);
    }
    else
    {
        Hex2Reg(private_k, crypto->ECC_K);
    }

    Hex2Reg(public_k1, crypto->ECC_X1);
    Hex2Reg(public_k2, crypto->ECC_Y1);

    crypto->ECC_CTL = (pCurve->GF == (int)CURVE_GF_2M) ? 0U : CRYPTO_ECC_CTL_FSEL_Msk;

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) |
                       ECCOP_POINT_MUL | CRYPTO_ECC_CTL_START_Msk;

    if (ecc_wait_complete(crypto) != 0)
    {
        return -1;
    }

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, secret_z);
    return 0;
}

int ECC_GenerateSecretZ_KS(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, int k_ksnum, char *private_k,
                           char public_x[], char public_y[],
                           int z_to_ks, int z_owner, char secret_z[])
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t ecc_ksctl;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    ecc_ksctl = CRYPTO_ECC_KSCTL_ECDH_Msk;

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
    }

    if (k_ksnum >= 0x80)
    {
        ecc_ksctl |= (0x2U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) |
                     CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)(k_ksnum - 0x80);
    }
    else if (k_ksnum >= 0)
    {
        ecc_ksctl |= (0x0U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) |
                     CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)k_ksnum;
    }
    else
    {
        Hex2Reg(private_k, crypto->ECC_K);
    }

    Hex2Reg(public_x, crypto->ECC_X1);
    Hex2Reg(public_y, crypto->ECC_Y1);

    if (z_to_ks)
    {
        ecc_ksctl |= ((uint32_t)z_owner << CRYPTO_ECC_KSCTL_OWNER_Pos) | CRYPTO_ECC_KSCTL_WDST_Msk;
    }

    crypto->ECC_KSCTL = ecc_ksctl;
    crypto->ECC_CTL = (pCurve->GF == (int)CURVE_GF_2M) ? 0U : CRYPTO_ECC_CTL_FSEL_Msk;

    ECC_CLR_INT_FLAG(crypto);
    crypto->ECC_CTL |= ((uint32_t)pCurve->key_len << CRYPTO_ECC_CTL_CURVEM_Pos) |
                       ECCOP_POINT_MUL | CRYPTO_ECC_CTL_START_Msk;

    if (ecc_wait_complete(crypto) != 0)
    {
        crypto->ECC_KSCTL = 0U;
        crypto->ECC_KSXY  = 0U;
        return -1;
    }

    crypto->ECC_KSCTL = 0U;
    crypto->ECC_KSXY  = 0U;

    if (z_to_ks)
    {
        return (int)(crypto->ECC_KSSTS & 0x1FU);
    }

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, secret_z);
    return 0;
}

int ECC_Write_N(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve)
{
    const ECC_CURVE *pCurve = NULL;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    return 0;
}

int ECC_GenerateSignature(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char *message,
                          char *d, char *k, char *R, char *S)
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t volatile temp_result1[18], temp_result2[18];
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i]  = 0U;
        crypto->ECC_X2[i] = 0U;
    }
    Hex2Reg(k, crypto->ECC_K);
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_MUL, 1) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_ADD, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result1[i] = crypto->ECC_X1[i];
    }
    Reg2Hex(pCurve->Echar, temp_result1, R);

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_X1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    crypto->ECC_Y1[0] = 0x1U;
    Hex2Reg(k, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_DIV, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result2[i] = crypto->ECC_X1[i];
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_X1[i] = temp_result1[i];
        crypto->ECC_Y1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(d, crypto->ECC_Y1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_MUL, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(message, crypto->ECC_Y1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_ADD, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = temp_result2[i];
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_MUL, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result2[i] = crypto->ECC_X1[i];
    }
    Reg2Hex(pCurve->Echar, temp_result2, S);
    return 0;
}

int ECC_GenerateSignature_KS(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char *message,
                             int d_ksnum, int k_ksnum, char *R, char *S)
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t volatile temp_result1[18], temp_result2[18];
    uint32_t ksxy;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i]  = 0U;
        crypto->ECC_X2[i] = 0U;
    }

    if (k_ksnum >= 0x80)
    {
        crypto->ECC_KSCTL = (0x2U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) |
                            CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)(k_ksnum - 0x80);
    }
    else
    {
        crypto->ECC_KSCTL = (0x0U << CRYPTO_ECC_KSCTL_RSSRCK_Pos) |
                            CRYPTO_ECC_KSCTL_RSRCK_Msk | (uint32_t)k_ksnum;
    }

    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_MUL | CRYPTO_ECC_CTL_ECDSAR_Msk, 1) != 0)
    {
        crypto->ECC_KSCTL = 0U;
        return -1;
    }
    crypto->ECC_KSCTL = 0U;

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_ADD, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result1[i] = crypto->ECC_X1[i];
    }
    Reg2Hex(pCurve->Echar, temp_result1, R);

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_X2[i] = temp_result1[i];
        crypto->ECC_Y2[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(message, crypto->ECC_Y2);

    ksxy = CRYPTO_ECC_KSXY_RSRCXY_Msk;
    if (k_ksnum >= 0x80)
    {
        ksxy |= (2U << CRYPTO_ECC_KSXY_RSSRCX_Pos) | (uint32_t)(k_ksnum - 0x80);
    }
    else
    {
        ksxy |= (0U << CRYPTO_ECC_KSXY_RSSRCX_Pos) | (uint32_t)k_ksnum;
    }

    if (d_ksnum >= 0x80)
    {
        ksxy |= (2U << CRYPTO_ECC_KSXY_RSSRCY_Pos) | (((uint32_t)(d_ksnum - 0x80)) << CRYPTO_ECC_KSXY_NUMY_Pos);
    }
    else
    {
        ksxy |= (0U << CRYPTO_ECC_KSXY_RSSRCY_Pos) | (((uint32_t)d_ksnum) << CRYPTO_ECC_KSXY_NUMY_Pos);
    }
    crypto->ECC_KSXY = ksxy;

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_DIV | CRYPTO_ECC_CTL_ECDSAS_Msk, 0) != 0)
    {
        crypto->ECC_KSXY = 0U;
        return -1;
    }
    crypto->ECC_KSXY = 0U;

    for (i = 0; i < 18; i++)
    {
        temp_result2[i] = crypto->ECC_X1[i];
    }
    Reg2Hex(pCurve->Echar, temp_result2, S);
    return 0;
}

int ECC_VerifySignature(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char *message,
                        char *public_k1, char *public_k2, char *R, char *S)
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t temp_result1[18], temp_result2[18];
    uint32_t temp_x[18], temp_y[18];
    char temp_hex_str[160];
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_X1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    crypto->ECC_Y1[0] = 0x1U;
    Hex2Reg(S, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_DIV, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result2[i]   = crypto->ECC_X1[i];
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = temp_result2[i];
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(message, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_MUL, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result1[i]   = crypto->ECC_X1[i];
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = temp_result2[i];
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(R, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_MUL, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result2[i] = crypto->ECC_X1[i];
    }

    ecc_init_curve(crypto, ecc_curve, &pCurve);
    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i]  = temp_result1[i];
        crypto->ECC_X2[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_MUL, 1) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_x[i] = crypto->ECC_X1[i];
        temp_y[i] = crypto->ECC_Y1[i];
    }

    ecc_init_curve(crypto, ecc_curve, &pCurve);
    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_K[i]  = temp_result2[i];
        crypto->ECC_X2[i] = 0U;
    }
    Hex2Reg(public_k1, crypto->ECC_X1);
    Hex2Reg(public_k2, crypto->ECC_Y1);
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_MUL, 1) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result1[i] = crypto->ECC_X1[i];
        temp_result2[i] = crypto->ECC_Y1[i];
    }

    ecc_init_curve(crypto, ecc_curve, &pCurve);
    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = temp_result1[i];
        crypto->ECC_Y1[i] = temp_result2[i];
        crypto->ECC_X2[i] = temp_x[i];
        crypto->ECC_Y2[i] = temp_y[i];
    }

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_ADD, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_x[i] = crypto->ECC_X1[i];
        temp_y[i] = crypto->ECC_Y1[i];
        crypto->ECC_N[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = temp_x[i];
        crypto->ECC_Y1[i] = 0U;
    }

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_ADD, 0) != 0)
    {
        return -1;
    }

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, temp_hex_str);
    return (ecc_strcmp(temp_hex_str, R) == 0) ? 0 : -2;
}

int ECC_VerifySignature_KS(CRYPTO_T *crypto, E_ECC_CURVE ecc_curve, char *message,
                           int x_ksnum, int y_ksnum, char *R, char *S)
{
    const ECC_CURVE *pCurve = NULL;
    uint32_t temp_result1[18], temp_result2[18];
    uint32_t temp_x[18], temp_y[18];
    char temp_hex_str[160];
    uint32_t ksxy;
    int i;

    if (ecc_init_curve(crypto, ecc_curve, &pCurve) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_X1[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    crypto->ECC_Y1[0] = 0x1U;
    Hex2Reg(S, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_DIV, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result2[i]   = crypto->ECC_X1[i];
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = temp_result2[i];
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(message, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_MUL, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result1[i]   = crypto->ECC_X1[i];
        crypto->ECC_N[i]  = 0U;
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = temp_result2[i];
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);
    Hex2Reg(R, crypto->ECC_X1);

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_MUL, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_result2[i] = crypto->ECC_X1[i];
    }

    ecc_init_curve(crypto, ecc_curve, &pCurve);
    for (i = 0; i < 18; i++)
    {
        crypto->ECC_K[i]  = temp_result1[i];
        crypto->ECC_X2[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_X2);

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_MUL, 1) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_x[i] = crypto->ECC_X1[i];
        temp_y[i] = crypto->ECC_Y1[i];
    }

    ecc_init_curve(crypto, ecc_curve, &pCurve);
    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = 0U;
        crypto->ECC_Y1[i] = 0U;
        crypto->ECC_K[i]  = temp_result2[i];
    }

    ksxy = CRYPTO_ECC_KSXY_RSRCXY_Msk;
    if (x_ksnum >= 0x80)
    {
        ksxy |= (2U << CRYPTO_ECC_KSXY_RSSRCX_Pos) | (uint32_t)(x_ksnum - 0x80);
    }
    else if (x_ksnum >= 0)
    {
        ksxy |= (0U << CRYPTO_ECC_KSXY_RSSRCX_Pos) | (uint32_t)x_ksnum;
    }
    else
    {
        return -3;
    }

    if (y_ksnum >= 0x80)
    {
        ksxy |= (2U << CRYPTO_ECC_KSXY_RSSRCY_Pos) | (((uint32_t)(y_ksnum - 0x80)) << CRYPTO_ECC_KSXY_NUMY_Pos);
    }
    else if (y_ksnum >= 0)
    {
        ksxy |= (0U << CRYPTO_ECC_KSXY_RSSRCY_Pos) | (((uint32_t)y_ksnum) << CRYPTO_ECC_KSXY_NUMY_Pos);
    }
    else
    {
        return -3;
    }
    crypto->ECC_KSXY = ksxy;

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_MUL, 0) != 0)
    {
        crypto->ECC_KSXY = 0U;
        return -1;
    }
    crypto->ECC_KSXY = 0U;

    for (i = 0; i < 18; i++)
    {
        temp_result1[i] = crypto->ECC_X1[i];
        temp_result2[i] = crypto->ECC_Y1[i];
    }

    ecc_init_curve(crypto, ecc_curve, &pCurve);
    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = temp_result1[i];
        crypto->ECC_Y1[i] = temp_result2[i];
        crypto->ECC_X2[i] = temp_x[i];
        crypto->ECC_Y2[i] = temp_y[i];
    }

    if (run_ecc_codec(crypto, pCurve, ECCOP_POINT_ADD, 0) != 0)
    {
        return -1;
    }

    for (i = 0; i < 18; i++)
    {
        temp_x[i] = crypto->ECC_X1[i];
        temp_y[i] = crypto->ECC_Y1[i];
        crypto->ECC_N[i] = 0U;
    }
    Hex2Reg((char *)pCurve->Eorder, crypto->ECC_N);

    for (i = 0; i < 18; i++)
    {
        crypto->ECC_X1[i] = temp_x[i];
        crypto->ECC_Y1[i] = 0U;
    }

    if (run_ecc_codec(crypto, pCurve, ECCOP_MODULE | MODOP_ADD, 0) != 0)
    {
        return -1;
    }

    Reg2Hex(pCurve->Echar, crypto->ECC_X1, temp_hex_str);
    return (ecc_strcmp(temp_hex_str, R) == 0) ? 0 : -2;
}

static int32_t check_rsa_buffer_size(uint32_t u32OpMode, uint32_t u32BufSize, uint32_t u32UseKS)
{
    static const uint32_t s_au32RsaBufSizeTbl[] =
    {
        sizeof(RSA_BUF_NORMAL_T),
        sizeof(RSA_BUF_CRT_T),
        sizeof(RSA_BUF_CRT_T),
        sizeof(RSA_BUF_SCAP_T),
        sizeof(RSA_BUF_CRT_SCAP_T),
        sizeof(RSA_BUF_CRT_SCAP_T),
        sizeof(RSA_BUF_KS_T)
    };

    if (u32UseKS)
    {
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_KS]) ? 0 : -1;
    }

    switch (u32OpMode)
    {
    case RSA_MODE_NORMAL:
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_NORMAL]) ? 0 : -1;
    case RSA_MODE_CRT:
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_CRT]) ? 0 : -1;
    case RSA_MODE_CRTBYPASS:
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_CRTBYPASS]) ? 0 : -1;
    case RSA_MODE_SCAP:
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_SCAP]) ? 0 : -1;
    case RSA_MODE_CRT_SCAP:
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_CRT_SCAP]) ? 0 : -1;
    case RSA_MODE_CRTBYPASS_SCAP:
        return (u32BufSize == s_au32RsaBufSizeTbl[BUF_CRTBYPASS_SCAP]) ? 0 : -1;
    default:
        return -1;
    }
}

int32_t RSA_Open(CRYPTO_T *crypto, uint32_t u32OpMode, uint32_t u32KeySize,
                 void *psRSA_Buf, uint32_t u32BufSize, uint32_t u32UseKS)
{
    if ((psRSA_Buf == NULL) || (check_rsa_buffer_size(u32OpMode, u32BufSize, u32UseKS) != 0))
    {
        return -1;
    }

    s_u32RsaOpMode = u32OpMode;
    s_pRSABuf = psRSA_Buf;
    crypto->RSA_CTL = u32OpMode | (u32KeySize << CRYPTO_RSA_CTL_KEYLENG_Pos);
    return 0;
}

int32_t RSA_SetKey(CRYPTO_T *crypto, char *Key)
{
    if (s_pRSABuf == NULL)
    {
        return -1;
    }

    Hex2Reg(Key, ((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaE);
    crypto->RSA_SADDR[2] = NU_CRYPTO_DMA_PA(&((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaE);
    return 0;
}

int32_t RSA_SetDMATransfer(CRYPTO_T *crypto, char *Src, char *n, char *P, char *Q)
{
    if (s_pRSABuf == NULL)
    {
        return -1;
    }

    Hex2Reg(Src, ((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaM);
    Hex2Reg(n, ((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaN);
    crypto->RSA_SADDR[0] = NU_CRYPTO_DMA_PA(&((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaM);
    crypto->RSA_SADDR[1] = NU_CRYPTO_DMA_PA(&((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaN);
    crypto->RSA_DADDR    = NU_CRYPTO_DMA_PA(&((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaOutput);

    if ((s_u32RsaOpMode & CRYPTO_RSA_CTL_CRT_Msk) && (s_u32RsaOpMode & CRYPTO_RSA_CTL_SCAP_Msk))
    {
        RSA_BUF_CRT_SCAP_T *buf = (RSA_BUF_CRT_SCAP_T *)s_pRSABuf;
        Hex2Reg(P, buf->au32RsaP);
        Hex2Reg(Q, buf->au32RsaQ);
        crypto->RSA_SADDR[3] = NU_CRYPTO_DMA_PA(&buf->au32RsaP);
        crypto->RSA_SADDR[4] = NU_CRYPTO_DMA_PA(&buf->au32RsaQ);
        crypto->RSA_MADDR[0] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpCp);
        crypto->RSA_MADDR[1] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpCq);
        crypto->RSA_MADDR[2] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpDp);
        crypto->RSA_MADDR[3] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpDq);
        crypto->RSA_MADDR[4] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpRp);
        crypto->RSA_MADDR[5] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpRq);
        crypto->RSA_MADDR[6] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpBlindKey);
    }
    else if (s_u32RsaOpMode & CRYPTO_RSA_CTL_CRT_Msk)
    {
        RSA_BUF_CRT_T *buf = (RSA_BUF_CRT_T *)s_pRSABuf;
        Hex2Reg(P, buf->au32RsaP);
        Hex2Reg(Q, buf->au32RsaQ);
        crypto->RSA_SADDR[3] = NU_CRYPTO_DMA_PA(&buf->au32RsaP);
        crypto->RSA_SADDR[4] = NU_CRYPTO_DMA_PA(&buf->au32RsaQ);
        crypto->RSA_MADDR[0] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpCp);
        crypto->RSA_MADDR[1] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpCq);
        crypto->RSA_MADDR[2] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpDp);
        crypto->RSA_MADDR[3] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpDq);
        crypto->RSA_MADDR[4] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpRp);
        crypto->RSA_MADDR[5] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpRq);
    }
    else if (s_u32RsaOpMode & CRYPTO_RSA_CTL_SCAP_Msk)
    {
        RSA_BUF_SCAP_T *buf = (RSA_BUF_SCAP_T *)s_pRSABuf;
        Hex2Reg(P, buf->au32RsaP);
        Hex2Reg(Q, buf->au32RsaQ);
        crypto->RSA_SADDR[3] = NU_CRYPTO_DMA_PA(&buf->au32RsaP);
        crypto->RSA_SADDR[4] = NU_CRYPTO_DMA_PA(&buf->au32RsaQ);
        crypto->RSA_MADDR[6] = NU_CRYPTO_DMA_PA(&buf->au32RsaTmpBlindKey);
    }

    return 0;
}

void RSA_Start(CRYPTO_T *crypto)
{
    crypto->RSA_CTL |= CRYPTO_RSA_CTL_START_Msk;
}

int32_t RSA_Read(CRYPTO_T *crypto, char *Output)
{
    static const uint32_t au32CntTbl[4] = {256U, 512U, 768U, 1024U};
    uint32_t u32CntIdx;

    if (s_pRSABuf == NULL)
    {
        return -1;
    }

    u32CntIdx = (crypto->RSA_CTL & CRYPTO_RSA_CTL_KEYLENG_Msk) >> CRYPTO_RSA_CTL_KEYLENG_Pos;
    Reg2Hex((int)au32CntTbl[u32CntIdx], ((RSA_BUF_NORMAL_T *)s_pRSABuf)->au32RsaOutput, Output);
    return 0;
}

int32_t RSA_SetKey_KS(CRYPTO_T *crypto, uint32_t u32KeyNum, uint32_t u32KSMemType, uint32_t u32BlindKeyNum)
{
    if (s_u32RsaOpMode & CRYPTO_RSA_CTL_SCAP_Msk)
    {
        crypto->RSA_KSCTL = (u32BlindKeyNum << CRYPTO_RSA_KSCTL_BKNUM_Pos) |
                            (u32KSMemType << CRYPTO_RSA_KSCTL_RSSRC_Pos) |
                            CRYPTO_RSA_KSCTL_RSRC_Msk | u32KeyNum;
    }
    else
    {
        crypto->RSA_KSCTL = (u32KSMemType << CRYPTO_RSA_KSCTL_RSSRC_Pos) |
                            CRYPTO_RSA_KSCTL_RSRC_Msk | u32KeyNum;
    }
    return 0;
}

int32_t RSA_SetDMATransfer_KS(CRYPTO_T *crypto, char *Src, char *n, uint32_t u32PNum,
                              uint32_t u32QNum, uint32_t u32CpNum, uint32_t u32CqNum, uint32_t u32DpNum,
                              uint32_t u32DqNum, uint32_t u32RpNum, uint32_t u32RqNum)
{
    RSA_BUF_KS_T *buf = (RSA_BUF_KS_T *)s_pRSABuf;

    if (buf == NULL)
    {
        return -1;
    }

    Hex2Reg(Src, buf->au32RsaM);
    Hex2Reg(n, buf->au32RsaN);
    crypto->RSA_SADDR[0] = NU_CRYPTO_DMA_PA(&buf->au32RsaM);
    crypto->RSA_SADDR[1] = NU_CRYPTO_DMA_PA(&buf->au32RsaN);
    crypto->RSA_DADDR    = NU_CRYPTO_DMA_PA(&buf->au32RsaOutput);

    if ((s_u32RsaOpMode & CRYPTO_RSA_CTL_CRT_Msk) || (s_u32RsaOpMode & CRYPTO_RSA_CTL_SCAP_Msk))
    {
        crypto->RSA_KSSTS[0] = (crypto->RSA_KSSTS[0] & ~(CRYPTO_RSA_KSSTS0_NUM0_Msk | CRYPTO_RSA_KSSTS0_NUM1_Msk)) |
                               (u32PNum << CRYPTO_RSA_KSSTS0_NUM0_Pos) |
                               (u32QNum << CRYPTO_RSA_KSSTS0_NUM1_Pos);
    }

    if (s_u32RsaOpMode & CRYPTO_RSA_CTL_CRT_Msk)
    {
        crypto->RSA_KSSTS[0] = (crypto->RSA_KSSTS[0] & ~(CRYPTO_RSA_KSSTS0_NUM2_Msk | CRYPTO_RSA_KSSTS0_NUM3_Msk)) |
                               (u32CpNum << CRYPTO_RSA_KSSTS0_NUM2_Pos) |
                               (u32CqNum << CRYPTO_RSA_KSSTS0_NUM3_Pos);
        crypto->RSA_KSSTS[1] = (u32DpNum << CRYPTO_RSA_KSSTS1_NUM4_Pos) |
                               (u32DqNum << CRYPTO_RSA_KSSTS1_NUM5_Pos) |
                               (u32RpNum << CRYPTO_RSA_KSSTS1_NUM6_Pos) |
                               (u32RqNum << CRYPTO_RSA_KSSTS1_NUM7_Pos);
    }

    return 0;
}

/** @} end of group CRYPTO_EXPORTED_FUNCTIONS */
/** @} end of group CRYPTO_Driver */
/** @} end of group Standard_Driver */
