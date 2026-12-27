"""Tek kaynak: devredeki her parça, her bacağın hangi ağa gittiği. PCB, şema, BOM hepsi buradan üretilir."""

P = []  # ref, value, sym(lib:name), footprint, mpn, lcsc, {pin:net}, block


def add(ref, val, sym, fp, mpn, lcsc, pins, block):
    P.append(dict(ref=ref, val=val, sym=sym, fp=fp, mpn=mpn, lcsc=lcsc, pins={str(k): v for k, v in pins.items()}, block=block))


R06 = "Resistor_SMD:R_0603_1608Metric"
C06 = "Capacitor_SMD:C_0603_1608Metric"
C08 = "Capacitor_SMD:C_0805_2012Metric"
RP = {
    "100R": ("0603WAF1000T5E", "C22775"),
    "150R": ("0603WAF1500T5E", "C22808"),
    "220R": ("0603WAF2200T5E", "C22962"),
    "1k": ("0603WAF1001T5E", "C21190"),
    "2k2": ("0603WAF2201T5E", "C4190"),
    "5k1": ("0603WAF5101T5E", "C23186"),
    "10k": ("0603WAF1002T5E", "C25804"),
    "100k": ("0603WAF1003T5E", "C25803"),
    "1M": ("0603WAF1004T5E", "C22935"),
}
CP = {
    "10p": ("CL10C100JB8NNNC", "C1634"),
    "15p": ("CL10C150JB8NNNC", "C1644"),
    "33p": ("CL10C330JB8NNNC", "C1663"),
    "47p": ("CL10C470JB8NNNC", "C1671"),
    "100p": ("CL10C101JB8NNNC", "C14858"),
    "180p C0G": ("CL10C181JB8NNNC", "C17096"),
    "330p C0G": ("CL10C331JB8NNNC", "C1664"),
    "470p C0G": ("GRM1885C1H471JA01D", "C85979"),
    "680p C0G": ("CL10C681JB8NNNC", "C30816"),
    "820p C0G": ("GRM1885C1H821JA01D", "C701305"),
    "1n5 C0G": ("GRM1885C1H152JA01D", "C162204"),
    "470p": ("CL10B471KB8NNNC", "C1620"),
    "1n": ("CL10B102KB8NNNC", "C1588"),
    "100n": ("CC0603KRX7R9BB104", "C14663"),
    "1u": ("CL10A105KB8NNNC", "C15849"),
    "10u": ("CL10A106KP8NNNC", "C19702"),
    "22u": ("CL21A226MAQNNNE", "C45783"),
}
rn = cn = 0


def R(val, a, b, block):
    global rn
    rn += 1
    m, l = RP[val]
    add(f"R{rn}", val, "Device:R", R06, m, l, {1: a, 2: b}, block)
    return f"R{rn}"


def C(val, a, b, block):
    global cn
    cn += 1
    m, l = CP[val]
    add(f"C{cn}", val, "Device:C", C08 if val == "22u" else C06, m, l, {1: a, 2: b}, block)
    return f"C{cn}"


G = "GND"
V = "3V3"
A = "AVCC"
# ---------- GÜÇ ----------
TB = "TerminalBlock:TerminalBlock_bornier-2_P5.08mm"
add("J2", "BATT 3xAA", "Connector:Screw_Terminal_01x02", TB, "WJ500V-5.08-2P", "C8465", {1: "BAT+", 2: G}, "PWR")
S23 = "Package_TO_SOT_SMD:SOT-23"
add("Q1", "AO3401A", "Transistor_FET:AO3401A", S23, "AO3401A", "C15127", {1: "VBUS", 2: "VSYS", 3: "BAT+"}, "PWR")
R("100k", "VBUS", G, "PWR")
SOD = "Diode_SMD:D_SOD-123"
add("D1", "B5819W", "Device:D_Schottky", SOD, "B5819W SL", "C8598", {1: "VSYS", 2: "VBUS"}, "PWR")
S25 = "Package_TO_SOT_SMD:SOT-23-5"
C("10u", "VSYS", G, "PWR")
add("U6", "AP2112K-3.3", "Regulator_Linear:AP2112K-3.3", S25, "AP2112K-3.3TRG1", "C51118", {1: "VSYS", 2: G, 3: "EN", 5: V}, "PWR")
C("22u", V, G, "PWR")
add("U7", "AP2112K-3.3", "Regulator_Linear:AP2112K-3.3", S25, "AP2112K-3.3TRG1", "C51118", {1: "VSYS", 2: G, 3: "EN", 5: A}, "PWR")
C("10u", "VSYS", G, "PWR")
C("22u", A, G, "PWR")
R("100k", "BAT+", "VBATS", "PWR")
R("100k", "VBATS", G, "PWR")
C("100n", "VBATS", G, "PWR")
# ---------- USB ----------
add(
    "J1",
    "USB-C",
    "Connector:USB_C_Receptacle_USB2.0_16P",
    "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12",
    "TYPE-C-31-M-12",
    "C165948",
    dict(A1=G, A12=G, B1=G, B12=G, A4="VBUS", A9="VBUS", B4="VBUS", B9="VBUS", A5="CC1", B5="CC2", A6="UDP", B6="UDP", A7="UDM", B7="UDM", S1=G),
    "USB",
)
R("5k1", "CC1", G, "USB")
R("5k1", "CC2", G, "USB")
add(
    "U8",
    "USBLC6-2SC6",
    "Power_Protection:USBLC6-2SC6",
    "Package_TO_SOT_SMD:SOT-23-6",
    "USBLC6-2SC6",
    "C7519",
    {1: "UDM", 2: G, 3: "UDP", 4: "USB_DP", 5: "VBUS", 6: "USB_DM"},
    "USB",
)
# ---------- İŞLEMCİ ----------
bitsX = ["PB5", "PB6", "PB7", "PB8", "PB9"]
bitsY = ["PC13", "PC14", "PC15", "PB4", "PB3"]
bitsZ = ["PB12", "PB13", "PB14", "PB15"]
pinno = dict(
    VBAT=1,
    PC13=2,
    PC14=3,
    PC15=4,
    PF0=5,
    PF1=6,
    NRST=7,
    PA0=8,
    PA1=9,
    PA2=10,
    PA3=11,
    PA4=12,
    PA5=13,
    PA6=14,
    PA7=15,
    PB0=16,
    PB1=17,
    PB2=18,
    VSSA=19,
    VREFP=20,
    VDDA=21,
    PB10=22,
    VSS1=23,
    VDD1=24,
    PB11=25,
    PB12=26,
    PB13=27,
    PB14=28,
    PB15=29,
    PA8=30,
    PA9=31,
    PA10=32,
    PA11=33,
    PA12=34,
    VSS2=35,
    VDD2=36,
    PA13=37,
    PA14=38,
    PA15=39,
    PB3=40,
    PB4=41,
    PB5=42,
    PB6=43,
    PB7=44,
    PB8=45,
    PB9=46,
    VSS3=47,
    VDD3=48,
)
mcu = dict(
    VBAT=V,
    PF0="OSC1",
    PF1="OSC2",
    NRST="NRST",
    PA0="XHI",
    PA1="YHI",
    PA2="ZHI",
    PA3="TXMON",
    PA4="XLO",
    PA5="YLO",
    PA6="ZLO",
    PA7="VBATS",
    PB0="TXPWM",
    PB1="TEST",
    PB2="HOLD",
    VSSA=G,
    VREFP=A,
    VDDA=A,
    PB10="BUZ",
    VSS1=G,
    VDD1=V,
    PB11="LED",
    PA8="SDA",
    PA9="SCL",
    PA10="MODE",
    PA11="USB_DM",
    PA12="USB_DP",
    VSS2=G,
    VDD2=V,
    PA13="SWDIO",
    PA14="SWCLK",
    PA15="BTN",
    VSS3=G,
    VDD3=V,
)
for i, p in enumerate(bitsX):
    mcu[p] = f"TX{i}"
for i, p in enumerate(bitsY):
    mcu[p] = f"TY{i}"
for i, p in enumerate(bitsZ):
    mcu[p] = f"TZ{i}"
add(
    "U1",
    "STM32G431CBT6",
    "MCU_ST_STM32G4:STM32G431CBTx",
    "Package_QFP:LQFP-48_7x7mm_P0.5mm",
    "STM32G431CBT6",
    "C529355",
    {pinno[k]: v for k, v in mcu.items()},
    "MCU",
)
for _ in range(3):
    C("100n", V, G, "MCU")
C("10u", V, G, "MCU")
C("100n", A, G, "MCU")
C("1u", A, G, "MCU")
C("100n", "NRST", G, "MCU")
add(
    "Y1",
    "24MHz 8pF 10ppm",
    "Device:Crystal_GND24",
    "Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm",
    "S3224000081040D1JB",
    "C700764",
    {1: "OSC1", 2: G, 3: "OSC2", 4: G},
    "MCU",
)
C("10p", "OSC1", G, "MCU")
C("10p", "OSC2", G, "MCU")
TS = "Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A"
add("SW4", "BOOT", "Switch:SW_Push", TS, "TS-1187A-B-A-B", "C318884", {1: V, 2: "BOOTB"}, "MCU")
R("1k", "BOOTB", "TX3", "MCU")
R("10k", "TX3", G, "MCU")  # TX3 = PB8 = BOOT0
add(
    "J7",
    "SWD (DNP)",
    "Connector_Generic:Conn_01x04",
    "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical",
    "",
    "",
    {1: V, 2: "SWDIO", 3: "SWCLK", 4: G},
    "MCU",
)
# ---------- KULLANICI ----------
# Mıknatıslı sürgü: kutunun duvarında delik yok. Mıknatıs sensörün önüne gelince çıkış GND'ye çekilir.
#   U10 = KAPALI konumu: regülatörlerin EN bacağını çeker, kart kapanır.   U11 = ARA konumu.   Mıknatıs yoksa: YAYIN
HL = "Sensor_Magnetic:DRV5033AJxDBZ"
add("U10", "DRV5032AJ OFF", HL, S23, "DRV5032AJDBZR", "C266120", {1: "VSYS", 2: "EN", 3: G}, "UI")
add("U11", "DRV5032AJ ARA", HL, S23, "DRV5032AJDBZR", "C266120", {1: V, 2: "MODE", 3: G}, "UI")
add("SW3", "BUTTON", "Switch:SW_Push", "Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A", "TS-1187A-B-A-B", "C318884", {1: "BTN", 2: G}, "UI")
add(
    "J6",
    "OLED 0.96",
    "Connector_Generic:Conn_01x04",
    "Connector_PinSocket_2.54mm:PinSocket_1x04_P2.54mm_Vertical",
    "2.54-1*4PFemale",
    "C2718488",
    {1: G, 2: V, 3: "SCL", 4: "SDA"},
    "UI",
)
R("5k1", "SCL", V, "UI")
R("5k1", "SDA", V, "UI")
C("1u", V, G, "UI")
# ivme + dönüş (gyro) sensörü. CS=1 -> I2C modu, SA0=0 -> adres 0x6A
add(
    "U5",
    "LSM6DS3TR-C",
    "Sensor_Motion:LSM6DS3",
    "Package_LGA:LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y",
    "LSM6DS3TR-C",
    "C967633",
    {5: V, 8: V, 12: V, 13: "SCL", 14: "SDA", 1: G, 2: G, 3: G, 6: G, 7: G},
    "UI",
)
C("100n", V, G, "UI")
add("BZ1", "MLT-8530", "Device:Buzzer", "Buzzer_Beeper:MagneticBuzzer_CUI_CMT-8504-100-SMT", "MLT-8530", "C94599", {1: V, 2: "BZD"}, "UI")
add("Q3", "AO3400A", "Transistor_FET:AO3400A", S23, "AO3400A", "C20917", {1: "BUZ", 2: G, 3: "BZD"}, "UI")
R("100k", "BUZ", G, "UI")
add("D2", "B5819W", "Device:D_Schottky", SOD, "B5819W SL", "C8598", {1: V, 2: "BZD"}, "UI")
R("1k", "LED", "LEDA", "UI")
add("D3", "RED LED", "Device:LED", "LED_SMD:LED_0603_1608Metric", "KT-0603R", "C2286", {1: G, 2: "LEDA"}, "UI")
# ---------- VERİCİ ----------
add(
    "U9",
    "74AC04",
    "74xx:74HC04",
    "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm",
    "SN74AC04DR",
    "C352940",
    {**{i: "TXPWM" for i in (1, 3, 5, 9, 11, 13)}, **{i: "DRV" for i in (2, 4, 6, 8, 10, 12)}, 7: G, 14: V},
    "TX",
)
R("10k", "TXPWM", V, "TX")
C("100n", V, G, "TX")
C("10u", V, G, "TX")
add("Q2", "AO3400A", "Transistor_FET:AO3400A", S23, "AO3400A", "C20917", {1: "HOLD", 2: G, 3: "DRV"}, "TX")
R("100k", "HOLD", G, "TX")
C("10p", "MX", "TXMON", "TX")
C("100p", "TXMON", G, "TX")
R("100k", "TXMON", "VMID", "TX")
# VMID yayında da açık kalır (TXMON buna yaslanıyor): 100k + 100k = 17 µA.  Oturma süresi 50k x 1 µF = 50 ms
R("100k", A, "VMID", "TX")
R("100k", "VMID", G, "TX")
C("1u", "VMID", G, "TX")
# ---------- ANTENLER: klemens + ayar kondansatörleri + yükselteç ----------
add("J3", "ANTEN X", "Connector:Screw_Terminal_01x02", TB, "WJ500V-5.08-2P", "C8465", {1: "DRV", 2: "MX"}, "X")
add("J4", "ANTEN Y", "Connector:Screw_Terminal_01x02", TB, "WJ500V-5.08-2P", "C8465", {1: G, 2: "MY"}, "Y")
add("J5", "ANTEN Z", "Connector:Screw_Terminal_01x02", TB, "WJ500V-5.08-2P", "C8465", {1: G, 2: "MZ"}, "Z")
BANK = {
    "X": ("1n5 C0G", ["47p", "100p", "180p C0G", "330p C0G", "680p C0G"]),
    "Y": ("470p C0G", ["15p", "33p", "47p", "100p", "180p C0G"]),
    "Z": ("820p C0G", ["47p", "100p", "180p C0G", "330p C0G"]),
}
q = 9
for ax, un in (("X", "U2"), ("Y", "U3"), ("Z", "U4")):
    M = "M" + ax
    base, bits = BANK[ax]
    C(base, M, G, ax)
    for i, b in enumerate(bits):
        q += 1
        n = f"N{ax}{i}"
        C(b, M, n, ax)
        add(f"Q{q}", "BSS138", "Transistor_FET:BSS138", S23, "BSS138", "C52895", {1: f"T{ax}{i}", 2: G, 3: n}, ax)
    I = "I" + ax
    C("47p" if ax == "X" else "1n", M, I, ax)
    add("D" + str({"X": 4, "Y": 5, "Z": 6}[ax]), "BAV99", "Diode:BAV99", S23, "BAV99,215", "C2500", {1: G, 2: A, 3: I}, ax)
    R("1M", I, "VMID", ax)
    R("1M", "TEST", M, ax)
    add(
        un,
        "OPA2365",
        "Amplifier_Operational:OPA2340",
        "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
        "OPA2365AIDR",
        "C130011",
        {1: "O1" + ax, 2: "F1" + ax, 3: I, 4: G, 5: "O1" + ax, 6: "F2" + ax, 7: "O2" + ax, 8: "AVOP"},
        ax,
    )
    R("2k2", "O1" + ax, "F1" + ax, ax)
    R("220R", "F1" + ax, "G1" + ax, ax)
    C("100n", "G1" + ax, G, ax)
    R("2k2", "O2" + ax, "F2" + ax, ax)
    R("100R", "F2" + ax, "G2" + ax, ax)
    C("100n", "G2" + ax, G, ax)
    R("1k", "O1" + ax, ax + "LO", ax)
    C("330p C0G", ax + "LO", G, ax)
    R("1k", "O2" + ax, ax + "HI", ax)
    C("330p C0G", ax + "HI", G, ax)  # 480 kHz alçak geçiren: katlanan gürültüyü keser
    C("100n", "AVOP", G, ax)
# sürgü sensörlerinin çevresi (en sona eklendi ki eski numaralar kaymasın)
R("100k", "EN", "VSYS", "UI")
C("100n", "VSYS", G, "UI")
C("100n", V, G, "UI")
# ---------- YÜKSELTEÇ BESLEMESİ ANAHTARI ----------
# OPA2365'ler kat başına 4.6 mA çeker, üçü 27.6 mA. Yayında işe yaramazlar.
# HOLD = 1 (ARA) -> Q25 iletir -> Q24'ün kapısı 0 -> AVOP = AVCC.   HOLD = 0 (YAYIN) -> yükselteçler kapalı
add("Q24", "AO3401A", "Transistor_FET:AO3401A", S23, "AO3401A", "C15127", {1: "OPG", 2: A, 3: "AVOP"}, "TX")
add("Q25", "BSS138", "Transistor_FET:BSS138", S23, "BSS138", "C52895", {1: "HOLD", 2: G, 3: "OPG"}, "TX")
R("100k", "OPG", A, "TX")
if __name__ == "__main__":
    from collections import defaultdict, Counter

    nets = defaultdict(list)
    for p in P:
        for k, v in p["pins"].items():
            nets[v].append(p["ref"] + "." + k)
    print(len(P), "parça", len(nets), "ağ")
    for n, l in nets.items():
        if len(l) < 2:
            print("TEK UÇ", n, l)
    c = Counter((p["val"], p["lcsc"]) for p in P)
    print(len(c), "çeşit")
    assert len(set(p["ref"] for p in P)) == len(P)
