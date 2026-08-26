# FPGA Arcade Tron (Nios V / RISC-V)

A bare-metal implementation of the classic Arcade Tron light cycle game, developed in C and running on an Intel DE10-Lite FPGA via a Nios V (RISC-V) soft-core processor. 

This project demonstrates hardware-software co-design, interrupt-driven architecture, and direct memory-mapped I/O manipulation without an underlying operating system.

## ⚙️ Hardware & Tech Stack
* **Target Board:** Intel DE10-Lite (Altera MAX 10 FPGA)
* **Processor:** Nios V (RISC-V architecture)
* **Language:** Bare-metal C
* **Interfaces:** VGA display controller, 7-Segment displays, Push buttons (KEYs), Slide switches (SWs), LEDs.

## 🚀 Technical Highlights

* **Interrupt-Driven Architecture:** Replaced blocking polling loops with an asynchronous, interrupt-driven state machine. 
  * **Machine Timer ISR:** Frame pacing and game ticks are strictly controlled by the RISC-V machine timer interrupt (`mtimer_ISR`), preventing CPU lockup and ensuring deterministic game speeds.
  * **Hardware Button ISR:** Player inputs trigger hardware interrupts (`key_ISR`). Implemented an input queuing system (`inq`, `queuedx`, `queuedy`) to reliably capture rapid double-taps without dropping inputs between clock ticks.
* **Bare-Metal Memory Manipulation:** Direct interaction with hardware peripherals by writing to base memory addresses (e.g., modifying the `FPGA_PIXEL_BUF_BASE` for VGA frame generation and `HEX3_HEX0_BASE` for live scorekeeping).
* **Autonomous Bot Logic:** Implemented basic look-ahead collision detection. The bot reads the active VGA pixel buffer a few pixels ahead of its current trajectory to dynamically pathfind and avoid walls/trails.
* **Configurable Hardware Speeds:** Game tick delay dynamically updates by polling the state of the DE10-Lite's hardware slide switches, adjusting difficulty on the fly.

## 🧠 Core Game Logic
The game operates in a continuous loop governed by `game_state`:
1. **Initialization:** Clears the VGA buffer, draws the arena boundaries, and resets player/bot positions.
2. **Active Play:** The timer ISR handles movement updates, trail generation, and collision checks.
3. **Collision Detection:** The system checks the pixel color at the next coordinate before moving. Hitting a non-black pixel triggers a death state.
4. **Scoring:** First to 9 points wins, filling the VGA display with the winning player's color. Scores are pushed dynamically to the 7-segment displays.

## 🛠️ How to Run
1. Synthesize the Nios V hardware system onto the Intel DE10-Lite using **Quartus Prime**.
2. Compile the C source code and load it into SDRAM via the **Intel FPGA Monitor Program** (or run virtually using CPUlator for the DE1-SoC).
3. Connect a VGA monitor to the FPGA board.
4. Use `KEY0`/`KEY1` for turning, and the slide switches `SW0`-`SW2` to adjust game speed.
