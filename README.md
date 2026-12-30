# iLLD_TC4D9_ADS_UART_CommandConsole

AURIX TC4D9 UART command console with LED pattern selection and TMADC AN41 access. This project is a separate copy of the completed AN41 project; the source project remains independent.

## UART setup

- ASCLIN0, 115200 baud, 8 data bits, no parity, 1 stop bit, no hardware flow control.
- Firmware pin configuration: TX P14.0 (`IfxAsclin0_TX_F_P14_0_OUT`), RX P14.1 (`IfxAsclin0_RXA_F_P14_1_IN`).
- The iLLD pin-map route is configured in firmware. Physical access to these pins on the actual board/header has not been confirmed; check the matching KIT_TC4D9XP_COM_TRB schematic before wiring an external adapter.
- If using an external USB-to-UART adapter, use a compatible logic-level interface, connect TX to RX and RX to TX, and connect ground. Do not connect the adapter's VCC pin. Do not connect an RS-232 voltage-level interface directly.
- Configure the terminal for 115200 8N1, disable local echo, and send commands terminated with CR, LF, or CRLF.

## Commands

| Command | Action |
| --- | --- |
| `help` | List commands. |
| `status` | Show the LED mode, ADC stream state, and current ADC state/result when available. |
| `led next` | Advance to the next LED pattern. |
| `led mode` | Report the selected LED pattern. |
| `led mode 0` | Select chase. |
| `led mode 1` | Select bounce. |
| `led mode 2` | Select all-blink. |
| `led mode 3` | Select binary counter. |
| `adc read` | Perform one AN41 conversion and print its raw result, even if streaming is off. |
| `adc stream on` | Enable periodic AN41 conversions and raw output. |
| `adc stream off` | Pause periodic AN41 conversions. |
| `gpio read` | Read and report the current commanded P00.6 level and sampled P00.6/P00.7 pin levels. |
| `gpio loopback` | Drive P00.6 low and high, report whether P00.7 follows each level, then restore the original P00.6 output level. |

The command line is limited to 63 printable characters. Backspace is supported. Unrecognized or overlength commands return an error.

## Startup and board behavior

- ADC streaming starts OFF. `adc read` remains available while streaming is off.
- When streaming is ON, one conversion is requested per main-loop cycle. The LED wait is configured as 300 ms; the sampling interval also includes ADC and UART processing, and has not been measured.
- UART RX is serviced during the LED wait in the existing 5 ms polling slices, so command echo/response does not wait for the full LED step. ADC conversion and UART transmit operations are synchronous and can still delay the main loop.
- While a command line is partially entered, periodic `AN41 raw` output is temporarily skipped so it does not interrupt the terminal input line. ADC conversions continue; raw output resumes after the command line is completed.
- `AN41 raw=<value>` is the unscaled ADC code; firmware does not convert it to volts.
- The eight LEDs continue their selected pattern independently of ADC streaming. `S301` short press cycles LED patterns and toggles the existing P00.6 GPIO output. A long press toggles ADC streaming.
- `gpio loopback` requires a jumper between P00.6 and P00.7 for a meaningful result. Before running it, ensure those pins are not connected to another output or external supply; the command actively drives P00.6 low and high, then restores its previous level. Without the jumper, P00.7 may float and the reported result is not meaningful.
- GPIO `MATCH` means the requested P00.6 level, sampled P00.6 level, and sampled P00.7 level all agree.

## ADS project

The copied project configuration targets KIT_TC4D9XP_COM_TRB and retains the existing ADS configurations. The silicon stepping is not confirmed. Open/import this directory in AURIX Development Studio and build the `TriCore Debug (GCC)` configuration.

## Manual check

The user reported successful UART interaction on the target board: `help` returned the command list, LED mode commands selected patterns, `adc read` returned an AN41 raw value, and `adc stream on` produced repeated raw samples. The TASKING build configuration was also attempted, but that build stopped because its license key was unavailable; this does not establish a successful TASKING build.
