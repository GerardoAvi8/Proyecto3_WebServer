#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>

// Servidor Web ----------------------------------------------------------------
const char* ssid = "Lebron GOAT";
const char* password = "12345678";

WebServer server(80);
// -----------------------------------------------------------------------------

// I2C -------------------------------------------------------------------------
#define I2CSlaveAddress1 0x27                     // STM32 con pantalla
#define I2CSlaveAddress2 0x18                     // STM32 con display

#define I2C_SDA 21
#define I2C_SCL 22
// -----------------------------------------------------------------------------

// External Wire.h equicalent error Codes
typedef enum{
  I2C_ERROR_OK = 0,
  I2C_ERROR_DEV,
  I2C_ERROR_ACK,
  I2C_ERROR_TIMEOUT,
  I2C_ERROR_BUS,
  I2C_ERROR_BUSY,
  I2C_ERROR_MEMORY,
  I2C_ERROR_CONTINUE,
  I2C_ERROR_NO_BEGIN
} i2c_err_t;

// Prototipos de habdlers del servidor web --------------------------------------
uint8_t g_parking_state = 0x00;
uint8_t g_libres = 8;

void handle_OnConnect();
void handle_NotFound();
// ------------------------------------------------------------------------------

void setup() 
{
  Serial.begin(115200);
  Wire.begin(I2C_SDA, I2C_SCL);

  delay(1000);

  // WIFI -----------------------------------------------------------------------
  Serial.println("Connecting to Wifi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED){
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\nWifi connected");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  // ---------------------------------------------------------------------------

  // SERVER --------------------------------------------------------------------
  server.on("/", handle_OnConnect);
  server.onNotFound(handle_NotFound);

  server.begin();
  Serial.println("HTTP server started");
  // ---------------------------------------------------------------------------

  // Escaneo-----------------------------------------------------------
  Serial.print("Scanning I2C...");
  byte error, address;
  int nDevices = 0;

  for(address = 1; address < 127; address++)
  {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();

    if(error == 0)
    {
      Serial.print("I2C device found at address 0x");
      if(address < 16)
      {
        Serial.print("0");
      }
      Serial.println(address, HEX);
      nDevices++;
    }

    else if(error == 4)
    {
      Serial.print("Unknow error at address 0x");
      if(address < 16)
      {
        Serial.print("0");
      }
      Serial.println(address, HEX);
    }
  }
  if (nDevices == 0)
  {
    Serial.println("No I2C devices found\n");
  }
  else
  {
    Serial.println("Scan done\n");
  }

  delay(2000);
  //---------------------------------------------------------------------------
}

void loop() 
{
  // Atendemos peticiones
  server.handleClient();

  // Guardamos los bits de los slaves
  uint8_t sensor_low = 0;                       // nibble bajo de STM32(1)
  uint8_t sensor_high = 0;                      // niblle altos de STM32(2)
  // --------------------------------

  // Leemos nibble bajo del esclavo (0x27)---------------------------------
  uint8_t bytesReceived = Wire.requestFrom(I2CSlaveAddress1, 1);
  if(bytesReceived == 1)
  {
    sensor_low = Wire.read() & 0x0F;          // Solo bits 0-3
  }else
  {
    Serial.println("No sensor data from SLAVE1");
  }
  // ---------------------------------------------------------------------

  // Leemos nibble alto del esclavo (0x18)--------------------------------
  bytesReceived = Wire.requestFrom(I2CSlaveAddress2, 1);
  if(bytesReceived == 1)
  {
    sensor_high = Wire.read() & 0XF0;         // Solo bits altos
  }else
  {
    Serial.println("No sensor data from SLAVE2");
  }
  //----------------------------------------------------------------------

  // Combinar los dos nibbles---------------------------------------------
  uint8_t parking_state = sensor_high | sensor_low;
  g_parking_state = parking_state;
  //----------------------------------------------------------------------

  // Calculamos espacios libres------------------------------------------------
  uint8_t ocupados = 0;
  for(int i = 0; i < 8; i++){
    if(parking_state & (1 << i)) ocupados++;
  }
  g_libres = 8 - ocupados;
  //---------------------------------------------------------------------------

  // Enviamos parking_state al esclavo1 (pantalla)-----------------------------
  Wire.beginTransmission(I2CSlaveAddress1);
  Wire.write(parking_state);
  uint8_t error = Wire.endTransmission(true);             // STOP
  //----------------------------------------------------------------------------

  // Enviamos parking_state al esclavo2 (display)-------------------------------
  Wire.beginTransmission(I2CSlaveAddress2);
  Wire.write(parking_state);
  error = Wire.endTransmission(true);                     // STOP
  //---------------------------------------------------------------------------

  delay(200);
}

void handle_OnConnect()
{
  // Iconos dinamicos
  auto getClassForSlot = [](uint8_t state, uint8_t bit) -> String {
    return (state & (1 << bit)) ? "ocupado" : "libre";
  };

  auto getIconForSlot = [](uint8_t state, uint8_t bit) -> String {
    return (state & (1 << bit)) ? "🚗" : "&nbsp;";
  };

  String pClass[8];
  String pIcon[8];
  for (uint8_t i = 0; i < 8; i++) {
    pClass[i] = getClassForSlot(g_parking_state, i);
    pIcon[i]  = getIconForSlot(g_parking_state, i);
  }

  String libresStr = String(g_libres);

  // Plantilla HTML
    String html = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Parqueomatic-Parking</title>

    <style>
        /* ==== VARIABLES ==== */
        :root {
            --color-fondo: #0b1020;
            --color-panel: #ffffff;
            --color-texto: #111827;
            --color-secundario: #6b7280;
            --color-libre: #16a34a;
            --color-ocupado: #dc2626;
            --color-fondo-slot: #f3f4f6;
        }

        /* ==== BASE ==== */
        * {
            box-sizing: border-box;
            margin: 0;
            padding: 0;
        }

        body {
            font-family: system-ui, -apple-system, "Segoe UI", sans-serif;
            background: radial-gradient(circle at top, #1e293b 0, #020617 60%);
            color: var(--color-texto);
            display: flex;
            flex-direction: column;
            min-height: 100vh;
        }

        /* ==== ENCABEZADO GENERAL ==== */
        header {
            padding: 1.8rem 2.5rem;
            color: #f9fafb;
        }

        header h1 {
            font-size: 2rem;
            font-weight: 600;
        }

        header p {
            font-size: 1.1rem;
            color: #9ca3af;
            margin-top: 0.3rem;
        }

        /* ==== CONTENEDOR Y PANEL ==== */
        .contenedor {
            max-width: 1100px;
            margin: 2rem auto 3rem;
            width: 100%;
            padding: 0 1.5rem;
        }

        .panel {
            background-color: var(--color-panel);
            border-radius: 20px;
            border: 1px solid #e5e7eb;
            box-shadow: 0 20px 40px rgba(0,0,0,0.18);
            padding: 2rem 2.2rem 2.5rem;
        }

        /* ==== TÍTULO DEL PANEL + LEYENDA ==== */
        .panel__encabezado {
            display: flex;
            justify-content: space-between;
            align-items: center;
            margin-bottom: 2rem;
        }

        .panel__titulo h2 {
            font-size: 1.7rem;
            font-weight: 600;
        }

        .panel__leyenda {
            display: flex;
            gap: 1.3rem;
            font-size: 1rem;
            color: var(--color-secundario);
        }

        .panel__leyenda-item {
            display: flex;
            align-items: center;
            gap: 0.5rem;
        }

        .panel__color {
            width: 22px;
            height: 12px;
            border-radius: 3px;
        }

        .panel__color--libre {
            background-color: var(--color-libre);
        }

        .panel__color--ocupado {
            background-color: var(--color-ocupado);
        }

        /* ==== PLANO DEL PARQUEO ==== */
        .plano {
            background-color: #f9fafb;
            border-radius: 14px;
            border: 1px solid #e5e7eb;
            padding: 2rem;
        }

        .plano__grid {
            display: grid;
            grid-template-columns: repeat(4, 1fr);
            column-gap: 2rem;
            row-gap: 4rem;
            justify-items: center;
            align-items: center;
        }

        @media (max-width: 800px) {
            .plano__grid {
                grid-template-columns: repeat(2, 1fr);
                row-gap: 3rem;
            }
        }

        /* ==== ESPACIOS ==== */
        .espacio {
            display: flex;
            flex-direction: column;
            align-items: center;
            gap: 0.6rem;
        }

        .espacio__label {
            font-size: 1rem;
            font-weight: 600;
            color: var(--color-secundario);
        }

        .espacio__cuadro {
            background-color: var(--color-fondo-slot);
            border: 6px solid transparent;
            border-radius: 16px;
            width: 130px;
            height: 130px;
            display: flex;
            justify-content: center;
            align-items: center;
            box-shadow: 0 8px 18px rgba(0,0,0,0.12);
            transition: transform 0.2s ease, border-color 0.25s ease;
            font-size: 2.8rem;
        }

        .espacio__cuadro:hover {
            transform: scale(1.06);
        }

        .espacio__cuadro.libre {
            border-color: var(--color-libre);
        }

        .espacio__cuadro.ocupado {
            border-color: var(--color-ocupado);
        }

        /* ==== INFO INFERIOR ==== */
        .info {
            margin-top: 2rem;
            text-align: center;
            color: var(--color-secundario);
            font-size: 1rem;
        }

        .info strong {
            color: var(--color-libre);
        }

        /* ==== PIE ==== */
        footer {
            margin-top: auto;
            padding: 1.3rem;
            text-align: center;
            color: #9ca3af;
            font-size: 0.85rem;
        }
    </style>
</head>
<body>

    <header>
        <h1>Panel de Parqueo</h1>
        <p>Sótano 1 &mdash; Estado actual</p>
    </header>

    <main class="contenedor">
        <section class="panel">

            <div class="panel__encabezado">
                <div class="panel__titulo">
                    <h2>Sótano 1</h2>
                </div>

                <div class="panel__leyenda">
                    <div class="panel__leyenda-item">
                        <span class="panel__color panel__color--libre"></span> Libre
                    </div>
                    <div class="panel__leyenda-item">
                        <span class="panel__color panel__color--ocupado"></span> Ocupado
                    </div>
                </div>
            </div>

            <div class="plano">
                <div class="plano__grid">

                    <!-- Fila superior (etiquetas arriba) -->
                    <div class="espacio">
                        <span class="espacio__label">P1</span>
                        <div class="espacio__cuadro {P1_CLASS}">{P1_ICON}</div>
                    </div>

                    <div class="espacio">
                        <span class="espacio__label">P2</span>
                        <div class="espacio__cuadro {P2_CLASS}">{P2_ICON}</div>
                    </div>

                    <div class="espacio">
                        <span class="espacio__label">P3</span>
                        <div class="espacio__cuadro {P3_CLASS}">{P3_ICON}</div>
                    </div>

                    <div class="espacio">
                        <span class="espacio__label">P4</span>
                        <div class="espacio__cuadro {P4_CLASS}">{P4_ICON}</div>
                    </div>

                    <!-- Fila inferior (etiquetas abajo) -->
                    <div class="espacio">
                        <div class="espacio__cuadro {P5_CLASS}">{P5_ICON}</div>
                        <span class="espacio__label">P5</span>
                    </div>

                    <div class="espacio">
                        <div class="espacio__cuadro {P6_CLASS}">{P6_ICON}</div>
                        <span class="espacio__label">P6</span>
                    </div>

                    <div class="espacio">
                        <div class="espacio__cuadro {P7_CLASS}">{P7_ICON}</div>
                        <span class="espacio__label">P7</span>
                    </div>

                    <div class="espacio">
                        <div class="espacio__cuadro {P8_CLASS}">{P8_ICON}</div>
                        <span class="espacio__label">P8</span>
                    </div>
                </div>

                <div class="info">
                    Espacios disponibles: <strong>{LIBRES} de 8</strong>
                </div>
            </div>

        </section>
    </main>

    <footer>
        Panel de parqueo &mdash; interfaz lista para integrar con tu sistema real.
    </footer>

</body>
</html>
)rawliteral";

  // Reemplazamos elementos
  html.replace("{P1_CLASS}", pClass[0]); html.replace("{P1_ICON}", pIcon[0]);
  html.replace("{P2_CLASS}", pClass[1]); html.replace("{P2_ICON}", pIcon[1]);
  html.replace("{P3_CLASS}", pClass[2]); html.replace("{P3_ICON}", pIcon[2]);
  html.replace("{P4_CLASS}", pClass[3]); html.replace("{P4_ICON}", pIcon[3]);
  html.replace("{P5_CLASS}", pClass[4]); html.replace("{P5_ICON}", pIcon[4]);
  html.replace("{P6_CLASS}", pClass[5]); html.replace("{P6_ICON}", pIcon[5]);
  html.replace("{P7_CLASS}", pClass[6]); html.replace("{P7_ICON}", pIcon[6]);
  html.replace("{P8_CLASS}", pClass[7]); html.replace("{P8_ICON}", pIcon[7]);

  html.replace("{LIBRES}", libresStr);

  server.send(200, "text/html", html);
}

void handle_NotFound()
{
  server.send(404, "text/plain", "Not Found");
}
