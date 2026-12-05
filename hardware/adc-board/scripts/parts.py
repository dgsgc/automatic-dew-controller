"""The dew board's parts and connections: the single source for build.py, check.py and the BOM.

Each part: ref -> (KiCad library, footprint, value, LCSC part, {pad: net}).
Models: the strap supply is chosen by fitting one 0-ohm link, R20 (12 V straps) or R21 (5 V straps).
"""

GPIO = {                       # the firmware's BOARD=pcb pin map (the Super Mini's, but CH2 on IO6 to free IO1)
    "OUT1": "IO0", "OUT2": "IO6", "VSENSE": "IO1",
    "PROBE1": "IO3", "PROBE2": "IO4",
    "SDA": "IO8", "SCL": "IO9",
}
# ESP32-C3-WROOM-02 pad numbers (KiCad RF_Module:ESP32-C3-WROOM-02)
WROOM = {"3V3": 1, "EN": 2, "IO4": 3, "IO5": 4, "IO6": 5, "IO7": 6, "IO8": 7, "IO9": 8, "GND": 9, "IO10": 10,
         "IO20": 11, "IO21": 12, "IO18": 13, "IO19": 14, "IO3": 15, "IO2": 16, "IO1": 17, "IO0": 18}

R0603, C0603, C0805, C1206 = ("Resistor_SMD", "R_0603_1608Metric"), ("Capacitor_SMD", "C_0603_1608Metric"), \
    ("Capacitor_SMD", "C_0805_2012Metric"), ("Capacitor_SMD", "C_1206_3216Metric")
SOD123 = ("Diode_SMD", "D_SOD-123")
LED0603 = ("LED_SMD", "LED_0603_1608Metric")
SOT23 = ("Package_TO_SOT_SMD", "SOT-23")
JACK = ("Connector_BarrelJack", "BarrelJack_Horizontal")

LCSC = {
    "10k": "C25804", "4.7k": "C23162", "5.1k": "C23186", "75k": "C23242", "100R": "C22775", "2.2k": "C4190",
    "100nF": "C14663", "1uF": "C15849", "10uF 25V": "C15850", "10uF 50V": "C13585", "22uF 25V": "C45783",
}

def wroom_pads():
    d = {WROOM[k]: k for k in WROOM}
    net = {1: "+3V3", 2: "EN", 9: "GND", 19: "GND",
           WROOM["IO0"]: "OUT1", WROOM["IO6"]: "OUT2", WROOM["IO1"]: "VSENSE",
           WROOM["IO3"]: "PROBE1", WROOM["IO4"]: "PROBE2", WROOM["IO8"]: "SDA", WROOM["IO9"]: "SCL",
           WROOM["IO18"]: "USB_DN", WROOM["IO19"]: "USB_DP", WROOM["IO2"]: "IO2",
           WROOM["IO20"]: "RXD", WROOM["IO21"]: "TXD"}
    return {str(k): v for k, v in net.items()}

PARTS = {
    # ---- 12 V input, polarity protection, fuse
    "J1": (*JACK, "12V IN", "C381116", {"1": "VIN_RAW", "2": "GND"}),
    "F1": ("Fuse", "Fuse_2920_7451Metric", "PTC 4A hold", "C960036", {"1": "VIN_RAW", "2": "VIN_F"}),
    # P-FET: drain to the fused input, source to +12V; its body diode starts it, the gate held low turns it on.
    "Q1": ("Package_SO", "SOIC-8_3.9x4.9mm_P1.27mm", "JMTP4407A", "C7527416",
           {"1": "+12V", "2": "+12V", "3": "+12V", "4": "Q1_G", "5": "VIN_F", "6": "VIN_F", "7": "VIN_F", "8": "VIN_F"}),
    "R1": (*R0603, "10k", LCSC["10k"], {"1": "Q1_G", "2": "GND"}),
    "C1": (*C1206, "10uF 50V", LCSC["10uF 50V"], {"1": "+12V", "2": "GND"}),
    "C2": (*C1206, "10uF 50V", LCSC["10uF 50V"], {"1": "+12V", "2": "GND"}),
    # ---- 5 V buck (LMR51430X, 500 kHz): datasheet table 9-1 values; 75k/10k gives 5.1 V
    "U2": ("Package_TO_SOT_SMD", "SOT-23-6", "LMR51430XDDCR", "C5185863",
           {"1": "GND", "2": "SW", "3": "+12V", "4": "FB", "5": "+12V", "6": "CB"}),
    "C3": (*C1206, "10uF 50V", LCSC["10uF 50V"], {"1": "+12V", "2": "GND"}),
    "C4": (*C0603, "100nF", LCSC["100nF"], {"1": "+12V", "2": "GND"}),
    "C5": (*C0603, "100nF", LCSC["100nF"], {"1": "CB", "2": "SW"}),
    "L1": ("Inductor_SMD", "L_Changjiang_FNR8040S", "6.8uH 4A", "C168125", {"1": "SW", "2": "+5V"}),
    "R2": (*R0603, "75k", LCSC["75k"], {"1": "+5V", "2": "FB"}),
    "R3": (*R0603, "10k", LCSC["10k"], {"1": "FB", "2": "GND"}),
    "C6": (*C0805, "22uF 25V", LCSC["22uF 25V"], {"1": "+5V", "2": "GND"}),
    "C7": (*C0805, "22uF 25V", LCSC["22uF 25V"], {"1": "+5V", "2": "GND"}),
    # ---- strap supply links: fit ONE. R20 = 12 V straps, R21 = 5 V straps (max 3 A in all)
    "R20": ("Resistor_SMD", "R_2512_6332Metric", "0R (12V straps)", "C46961764", {"1": "+12V", "2": "VSTRAP"}),
    "R21": ("Resistor_SMD", "R_2512_6332Metric", "0R (5V straps)", "C46961764", {"1": "+5V", "2": "VSTRAP"}),
    # ---- logic supply: buck or USB, through diodes, then 3.3 V
    "D1": (*SOD123, "B5819W", "C8598", {"1": "+5V_SYS", "2": "+5V"}),        # pad 1 = cathode
    "D2": (*SOD123, "B5819W", "C8598", {"1": "+5V_SYS", "2": "VBUS"}),
    "C8": (*C0805, "10uF 25V", LCSC["10uF 25V"], {"1": "+5V_SYS", "2": "GND"}),
    "U3": ("Package_TO_SOT_SMD", "SOT-23-5", "ME6211C33M5G-N", "C82942",
           {"1": "+5V_SYS", "2": "GND", "3": "+5V_SYS", "5": "+3V3"}),
    "C9": (*C0805, "10uF 25V", LCSC["10uF 25V"], {"1": "+3V3", "2": "GND"}),
    "C10": (*C0603, "100nF", LCSC["100nF"], {"1": "+3V3", "2": "GND"}),
    "D9": (*LED0603, "red (power)", "C2286", {"1": "LED_PWR", "2": "+3V3"}),   # LED pad 1 = cathode
    "R23": (*R0603, "2.2k", LCSC["2.2k"], {"1": "LED_PWR", "2": "GND"}),
    # ---- ESP32-C3 module, reset and boot
    "U1": ("RF_Module", "ESP32-C3-WROOM-02", "ESP32-C3-WROOM-02-N4", "C2934560", wroom_pads()),
    "R4": (*R0603, "10k", LCSC["10k"], {"1": "+3V3", "2": "EN"}),
    "C11": (*C0603, "1uF", LCSC["1uF"], {"1": "EN", "2": "GND"}),
    "R5": (*R0603, "10k", LCSC["10k"], {"1": "+3V3", "2": "IO2"}),
    "SW1": ("Button_Switch_SMD", "SW_Push_1P1T_XKB_TS-1187A", "RESET", "C318884", {"1": "EN", "2": "GND"}),
    "SW2": ("Button_Switch_SMD", "SW_Push_1P1T_XKB_TS-1187A", "BOOT", "C318884", {"1": "SCL", "2": "GND"}),
    # ---- USB-C (power and programming)
    "J5": ("Connector_USB", "USB_C_Receptacle_HRO_TYPE-C-31-M-12", "USB-C", "C165948",
           {"A4": "VBUS", "A9": "VBUS", "B4": "VBUS", "B9": "VBUS", "A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND",
            "A5": "CC1", "B5": "CC2", "A6": "USB_DP", "B6": "USB_DP", "A7": "USB_DN", "B7": "USB_DN", "SH": "GND"}),
    "R6": (*R0603, "5.1k", LCSC["5.1k"], {"1": "CC1", "2": "GND"}),
    "R7": (*R0603, "5.1k", LCSC["5.1k"], {"1": "CC2", "2": "GND"}),
    # ---- sensor (SHT31 / SHT40 on a cable): 1 3V3, 2 GND, 3 SCL, 4 SDA
    "J6": ("Connector_JST", "JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical", "SENSOR", "C144395",
           {"1": "+3V3", "2": "GND", "3": "SCL", "4": "SDA"}),
    "R8": (*R0603, "4.7k", LCSC["4.7k"], {"1": "+3V3", "2": "SDA"}),
    "R9": (*R0603, "4.7k", LCSC["4.7k"], {"1": "+3V3", "2": "SCL"}),
    "C12": (*C0603, "100nF", LCSC["100nF"], {"1": "+3V3", "2": "GND"}),
    # ---- strap thermistors (optional): 10k NTC from 3V3 to the pin, 10k to GND
    "J7": ("Connector_JST", "JST_PH_B2B-PH-K_1x02_P2.00mm_Vertical", "PROBE1", "C131337", {"1": "+3V3", "2": "PROBE1"}),
    "J8": ("Connector_JST", "JST_PH_B2B-PH-K_1x02_P2.00mm_Vertical", "PROBE2", "C131337", {"1": "+3V3", "2": "PROBE2"}),
    "R10": (*R0603, "10k", LCSC["10k"], {"1": "PROBE1", "2": "GND"}),
    "R11": (*R0603, "10k", LCSC["10k"], {"1": "PROBE2", "2": "GND"}),
    "C13": (*C0603, "100nF", LCSC["100nF"], {"1": "PROBE1", "2": "GND"}),
    "C14": (*C0603, "100nF", LCSC["100nF"], {"1": "PROBE2", "2": "GND"}),
    # ---- input voltage sense: 75k/10k (12 V reads 1.41 V, 20 V reads 2.35 V) on IO1 (ADC1), filtered
    "R24": (*R0603, "75k", LCSC["75k"], {"1": "+12V", "2": "VSENSE"}),
    "R25": (*R0603, "10k", LCSC["10k"], {"1": "VSENSE", "2": "GND"}),
    "C15": (*C0603, "100nF", LCSC["100nF"], {"1": "VSENSE", "2": "GND"}),
}

# ---- two strap channels: low-side N-FET, gate resistor and pull-down, flyback diode, LED on the GPIO
CHANNELS = [  # (n, jack, fet, Rg, Rpd, flyback, led, Rled)
    (1, "J2", "Q2", "R12", "R15", "D3", "D6", "R18"),
    (2, "J3", "Q3", "R13", "R16", "D4", "D7", "R19"),
]
for n, j, q, rg, rpd, dfly, led, rled in CHANNELS:
    PARTS[j] = (*JACK, f"OUT{n}", "C381116", {"1": "VSTRAP", "2": f"STRAP{n}_N"})
    PARTS[q] = (*SOT23, "AO3400A", "C20917", {"1": f"G{n}", "2": "GND", "3": f"STRAP{n}_N"})
    PARTS[rg] = (*R0603, "100R", LCSC["100R"], {"1": f"OUT{n}", "2": f"G{n}"})
    PARTS[rpd] = (*R0603, "10k", LCSC["10k"], {"1": f"G{n}", "2": "GND"})
    PARTS[dfly] = (*SOD123, "B5819W", "C8598", {"1": "VSTRAP", "2": f"STRAP{n}_N"})
    PARTS[led] = (*LED0603, "red", "C2286", {"1": f"LED{n}", "2": f"OUT{n}"})
    PARTS[rled] = (*R0603, "2.2k", LCSC["2.2k"], {"1": f"LED{n}", "2": "GND"})

# Parts JLCPCB fits for each model (everything except the other model's link)
MODELS = {"12v": [r for r in PARTS if r != "R21"], "5v": [r for r in PARTS if r != "R20"]}
THT = {"J1", "J2", "J3", "J6", "J7", "J8"}
