import csv

# ---- Settings ----
CSV_FILE = "log009.csv"   # your file name
TIME_COLUMN = "t_us"        # column header for time
ANGLE_COLUMN = "roll"      # column header for edge (roll) angle, degrees
PITCH_COLUMN = "pitch"      # column header for pitch angle, degrees
THRESHOLD = 20              # degrees needed to start a turn

left_turns = 0
right_turns = 0
max_left_angle = 0          # most positive edge angle seen
max_right_angle = 0         # most negative edge angle seen
max_pitch = 0               # steepest pitch seen (either direction)
turns = []                  # list of (direction, start_time, end_time, peak_angle)

state = "neutral"           # "neutral", "left" or "right"
turn_start = None
turn_peak = 0

with open(CSV_FILE, newline="") as f:
    reader = csv.DictReader(f)
    for row in reader:
        t = float(row[TIME_COLUMN])
        angle = -float(row[ANGLE_COLUMN])
        pitch = float(row[PITCH_COLUMN])

        # Track overall maximum edge angles
        if angle > max_left_angle:
            max_left_angle = angle
        if angle < max_right_angle:
            max_right_angle = angle

        # Track steepest pitch (abs ignores whether downhill is + or -)
        if abs(pitch) > max_pitch:
            max_pitch = abs(pitch)

        if state == "neutral":
            # A turn starts when the angle passes the threshold
            if angle > THRESHOLD:
                state, turn_start, turn_peak = "left", t, angle
            elif angle < -THRESHOLD:
                state, turn_start, turn_peak = "right", t, angle

        elif state == "left":
            turn_peak = max(turn_peak, angle)
            # The left turn ends when the angle comes back to zero or below
            if angle <= 0:
                left_turns += 1
                turns.append(("left", turn_start, t, turn_peak))
                state = "neutral"

        elif state == "right":
            turn_peak = min(turn_peak, angle)
            # The right turn ends when the angle comes back to zero or above
            if angle >= 0:
                right_turns += 1
                turns.append(("right", turn_start, t, turn_peak))
                state = "neutral"


# ---- Averages of the peak edge angle in each turn ----
def average(values):
    if len(values) == 0:
        return 0
    return sum(values) / len(values)

left_peaks = [abs(peak) for direction, start, end, peak in turns if direction == "left"]
right_peaks = [abs(peak) for direction, start, end, peak in turns if direction == "right"]
all_peaks = left_peaks + right_peaks

print(f"Left turns:  {left_turns}")
print(f"Right turns: {right_turns}")
print(f"Max left edge angle:  {max_left_angle:.1f} degrees")
print(f"Max right edge angle: {abs(max_right_angle):.1f} degrees")
print(f"Max pitch (steepness): {max_pitch:.1f} degrees")
print()
print(f"Average peak edge angle, left turns:  {average(left_peaks):.1f} degrees")
print(f"Average peak edge angle, right turns: {average(right_peaks):.1f} degrees")
print(f"Average peak edge angle, all turns:   {average(all_peaks):.1f} degrees")
print()
for i, (direction, start, end, peak) in enumerate(turns, 1):
    print(f"Turn {i}: {direction:5}  {start:.2f}s to {end:.2f}s  peak {abs(peak):.1f} degrees")