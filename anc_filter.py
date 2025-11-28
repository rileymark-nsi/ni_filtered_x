import nidaqmx
import numpy as np
from nidaqmx.constants import AcquisitionType, Edge
from time import perf_counter

# ========== CONFIGURATION ==========
INPUT_CHANNEL = "cDAQ9189-1EDBB48Mod1/ai0"     # NI 9222 channel
OUTPUT_CHANNEL = "cDAQ9189-1EDBB48Mod2/ao0"    # NI 9263 channel
SAMPLE_RATE = 8000                    # Hz
FRAME_SIZE = 16                        # Samples per read/write
TIMEOUT = 1.0                          # Seconds for DAQ wait

# ========== DSP Placeholder ==========
def your_dsp_algorithm(input_frame):
    # TODO: Replace this with your actual FxLMS or filtering logic
    # For testing, just invert the signal
    return -input_frame

# ========== TASK SETUP ==========

# Create input and output tasks
input_task = nidaqmx.Task()
output_task = nidaqmx.Task()

try:
    # Analog Input (9222)
    input_task.ai_channels.add_ai_voltage_chan(
        INPUT_CHANNEL,
        min_val=-10.0, max_val=10.0
    )
    input_task.timing.cfg_samp_clk_timing(
        rate=SAMPLE_RATE,
        sample_mode=AcquisitionType.CONTINUOUS,
        samps_per_chan=FRAME_SIZE
    )

    input_task.in_stream.input_buf_size = 10 * FRAME_SIZE

    # Analog Output (9263)
    output_task.ao_channels.add_ao_voltage_chan(
        OUTPUT_CHANNEL,
        min_val=-10.0, max_val=10.0
    )
    output_task.timing.cfg_samp_clk_timing(
        rate=SAMPLE_RATE,
        sample_mode=AcquisitionType.CONTINUOUS,
        samps_per_chan=FRAME_SIZE
    )

    output_task.out_stream.regen_mode = nidaqmx.constants.RegenerationMode.DONT_ALLOW_REGENERATION
    output_task.out_stream.output_buf_size = 4 * FRAME_SIZE  # or larger

    # Pre-write zeros to start output stream cleanly
    output_task.write(
        np.zeros(FRAME_SIZE),
        auto_start=False
    )

    # Start both tasks
    output_task.start()
    input_task.start()

    print("Streaming started. Press Ctrl+C to stop.")

    # ========== MAIN LOOP ==========
    while True:
        start_time = perf_counter()

        # Read FRAME_SIZE samples from mic input (blocking call)
        input_data = input_task.read(
            number_of_samples_per_channel=FRAME_SIZE,
            timeout=TIMEOUT
        )
        input_data = np.array(input_data)

        # === DSP PROCESSING PLACEHOLDER ===
        output_data = your_dsp_algorithm(input_data)

        # Write processed samples to output channel
        output_task.write(
            output_data.tolist(),
            auto_start=False
        )

        # Print latency debug info (optional)
        loop_time_ms = (perf_counter() - start_time) * 1000
        print(f"Loop latency: {loop_time_ms:.2f} ms")

except KeyboardInterrupt:
    print("Stopping...")

finally:
    input_task.stop()
    output_task.stop()
    input_task.close()
    output_task.close()
    print("DAQ tasks closed.")
