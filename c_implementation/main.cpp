#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <NIDAQmx.h>

#define SAMPLE_RATE       24000
#define FRAME_SIZE        16
#define CHANNEL_INPUT     "cDAQ9189-1EDBB48Mod1/ai0"
#define CHANNEL_OUTPUT    "cDAQ9189-1EDBB48Mod2/ao0"

#define PREFILL_FRAMES    128
#define PREFILL_SAMPLES   (FRAME_SIZE * PREFILL_FRAMES)

TaskHandle inputTask = 0;
TaskHandle outputTask = 0;
int keepRunning = 1;

// ===== DSP function =====
void process_frame(const double* input, double* output, int length) {
    for (int i = 0; i < length; i++) {
        output[i] = input[i];  // Identity (for testing); replace with real DSP
    }

    printf("%f\n", output[1]);
}

// ===== Error checking helper =====
void checkError(int32 error) {
    if (error < 0) {
        char errBuff[2048] = {'\0'};
        DAQmxGetExtendedErrorInfo(errBuff, 2048);
        fprintf(stderr, "\nDAQmx Error: %s\n", errBuff);
        if (inputTask) DAQmxStopTask(inputTask);
        if (outputTask) DAQmxStopTask(outputTask);
        if (inputTask) DAQmxClearTask(inputTask);
        if (outputTask) DAQmxClearTask(outputTask);
        exit(EXIT_FAILURE);
    }
}

// ===== Ctrl+C cleanup handler =====
void intHandler(int dummy) {
    keepRunning = 0;
    printf("\nStopping...\n");
}

int main(void) {
    signal(SIGINT, intHandler);  // Handle Ctrl+C

    double inputBuffer[FRAME_SIZE] = {0.0};
    double outputBuffer[FRAME_SIZE] = {0.0};
    int32 samplesRead = 0;
    int32 samplesWritten = 0;

    // ===== Input Task Setup =====
    checkError(DAQmxCreateTask("", &inputTask));
    checkError(DAQmxCreateAIVoltageChan(
        inputTask,
        CHANNEL_INPUT,
        "",
        DAQmx_Val_Diff,      // Differential input
        -10.0,
        10.0,
        DAQmx_Val_Volts,
        NULL
    ));
    checkError(DAQmxCfgSampClkTiming(
        inputTask,
        "",
        SAMPLE_RATE,
        DAQmx_Val_Rising,
        DAQmx_Val_ContSamps,
        FRAME_SIZE
    ));

    // ===== Output Task Setup =====
    checkError(DAQmxCreateTask("", &outputTask));
    checkError(DAQmxCreateAOVoltageChan(
        outputTask,
        CHANNEL_OUTPUT,
        "",
        -10.0,
        10.0,
        DAQmx_Val_Volts,
        NULL
    ));
    checkError(DAQmxCfgSampClkTiming(
        outputTask,
        "",
        SAMPLE_RATE,
        DAQmx_Val_Rising,
        DAQmx_Val_ContSamps,
        PREFILL_SAMPLES  // Larger buffer for safety
    ));

    // Increase buffer size
    checkError(DAQmxCfgOutputBuffer(outputTask, PREFILL_SAMPLES));

    // Disable regeneration for real-time streaming
    checkError(DAQmxSetWriteRegenMode(outputTask, DAQmx_Val_DoNotAllowRegen));

    // ===== Pre-fill output buffer with silence =====
    double prefill[PREFILL_SAMPLES] = {0.0};
    checkError(DAQmxWriteAnalogF64(
        outputTask,
        PREFILL_SAMPLES,
        FALSE,  // do not auto-start
        10.0,
        DAQmx_Val_GroupByChannel,
        prefill,
        &samplesWritten,
        NULL
    ));

    // ===== Start Tasks =====
    checkError(DAQmxStartTask(inputTask));
    checkError(DAQmxStartTask(outputTask));  // Start output first


    printf("Streaming started. Press Ctrl+C to stop.\n");

    // ===== Main Loop =====
    while (keepRunning) {
        checkError(DAQmxReadAnalogF64(
            inputTask,
            FRAME_SIZE,
            10.0,  // timeout
            DAQmx_Val_GroupByChannel,
            inputBuffer,
            FRAME_SIZE,
            &samplesRead,
            NULL
        ));

        if (samplesRead == FRAME_SIZE) {
            process_frame(inputBuffer, outputBuffer, FRAME_SIZE);

            checkError(DAQmxWriteAnalogF64(
                outputTask,
                FRAME_SIZE,
                FALSE,  // no auto-start
                10.0,
                DAQmx_Val_GroupByChannel,
                outputBuffer,
                &samplesWritten,
                NULL
            ));
        }
    }

    // ===== Cleanup =====
    DAQmxStopTask(inputTask);
    DAQmxStopTask(outputTask);
    DAQmxClearTask(inputTask);
    DAQmxClearTask(outputTask);

    printf("DAQ tasks stopped and cleared.\n");
    return 0;
}
