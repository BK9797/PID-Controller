import serial
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
from collections import deque
import re

# =========================
# SERIAL CONFIG
# =========================
PORT = 'COM3'   # CHANGE THIS
BAUD = 4800

ser = serial.Serial(PORT, BAUD, timeout=1)

# =========================
# DATA STORAGE
# =========================
MAX_POINTS = 100

x = deque(maxlen=MAX_POINTS)

desired_data = deque(maxlen=MAX_POINTS)
feedback_data = deque(maxlen=MAX_POINTS)

error_data = deque(maxlen=MAX_POINTS)
pwm_data = deque(maxlen=MAX_POINTS)

counter = 0

# =========================
# CREATE 2 GRAPHS
# =========================
fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(12, 8))

# Graph 1 -> Desired & Feedback
desired_line, = ax1.plot([], [], label='Desired')
feedback_line, = ax1.plot([], [], label='Feedback')

ax1.set_title("Desired vs Feedback")
ax1.set_xlabel("Samples")
ax1.set_ylabel("ADC Value")
ax1.legend()
ax1.grid(True)

# Graph 2 -> Error & PWM
error_line, = ax2.plot([], [], label='Error')
pwm_line, = ax2.plot([], [], label='PWM')

ax2.set_title("Error and PWM")
ax2.set_xlabel("Samples")
ax2.set_ylabel("Value")
ax2.legend()
ax2.grid(True)

# =========================
# REGEX PARSER
# Expected format:
# Desired=500 Feedback=480 Error=20 PWM=130
# =========================
pattern = re.compile(
    r'Desired=(\d+)\s+Feedback=(\d+)\s+Error=([-+]?\d*\.?\d+)\s+PWM=(\d+)'
)

# =========================
# UPDATE FUNCTION
# =========================
def update(frame):
    global counter

    try:
        line = ser.readline().decode('utf-8').strip()

        print(line)

        match = pattern.search(line)

        if match:
            desired = int(match.group(1))
            feedback = int(match.group(2))
            error = float(match.group(3))
            pwm = int(match.group(4))

            # Store values
            x.append(counter)

            desired_data.append(desired)
            feedback_data.append(feedback)

            error_data.append(error)
            pwm_data.append(pwm)

            counter += 1

            # Update graph 1
            desired_line.set_data(x, desired_data)
            feedback_line.set_data(x, feedback_data)

            # Update graph 2
            error_line.set_data(x, error_data)
            pwm_line.set_data(x, pwm_data)

            # Auto-scale graph 1
            ax1.relim()
            ax1.autoscale_view()

            # Auto-scale graph 2
            ax2.relim()
            ax2.autoscale_view()

    except Exception as e:
        print("Error:", e)

    return (
        desired_line,
        feedback_line,
        error_line,
        pwm_line
    )

# =========================
# START ANIMATION
# =========================
ani = FuncAnimation(fig, update, interval=100)

plt.tight_layout()
plt.show()

# =========================
# CLOSE SERIAL
# =========================
ser.close()