# PERLA · Report 1 (the data) and the model

Course: M6 Machine Learning and IoT apps. Team 6, group 604.

Project: **PERLA** (Plataforma Electromiográfica de Rehabilitación Lúdica Adaptativa), a rehabilitation game for children with cerebral palsy at Instituto Nuevo Amanecer. In PERLA, the child closes the hand and a robotic turtle moves. Before this work, the turtle moved when the RMS of one surface EMG channel passed a threshold set by hand. Here we build the data and train a model to replace that threshold: **tell a contraction of the forearm muscles from rest, with one muscle signal of the forearm.**

**Result:** the chosen model (one RMS threshold of 37.2 mV on 250 ms windows) is **82.8 % right** on two sessions it never saw (goal: more than 75 %). It runs on the ESP32 as plain C, and it moved the turtle in a live test on 23 November 2026.

## The team

| Member code | GitHub user | In charge of | AI tool |
|---|---|---|---|
| M01 | @LupitaMotaReyes | Data and metadata, cue video and photos | Claude |
| M02 | @vicbelar @vbeaawss | Recording app (Captura ML), cue video and photos, Readme | Claude |
| M03 | @a00842656-spec | Trial protocol in the app, quality report, Readme, ESP32 firmware, ML code (`code/`), model in C, whale monitor | Claude |
| M04 | @a01567262-sys | Readme, Decisions, rationale, AI screenshot| Claude |


Every member has at least one commit. See the commit list of this repository. We measure one person, member M02. In the data that person has the code P01.

## The eight parts

### 1. Data acquisition
24 recordings, 120 trials, 6 sessions, 1 person. Disposable Ag/AgCl gel electrodes about 2 cm apart. One channel of surface EMG on the finger flexors and the flexor carpi radialis of the right forearm, with the PERLA circuit (AD620 instrumentation amplifier with a total gain of 10, 8th-order band-pass 10 to 300 Hz, 8th-order notch at 60 Hz, offset to 1.65 V) and an ESP32 that samples at **1000 Hz** with a hardware timer. The ESP32 sends two channels over Bluetooth to our web app [Captura ML](https://vicbelar.github.io/Machine-Learning-APP/) (its code is in this repository, see `APP.md`):

- `raw_mV`: the input of the converter, in millivolts, with no digital filter. It is the analog output of the circuit, so it is already filtered by the analog stage.
- `emg_mV`: the same signal after the digital filters of PERLA (see `PROTOCOL.md`).

The app stores every sample in the browser and exports the files. Nothing is saved on the ESP32.

**Evidence:** `data/raw/` (24 files), `data/metadata.csv` (24 rows), `cue/`, the app (`index.html`, `app.js`, `style.css`) and the firmware (`firmware/EMG_Captura_BLE/`).

### 2. Task
The person contracts the muscles of the right forearm (*contracción*) and holds the contraction during the whole action window (3 s), then relaxes. These are the muscles a child uses to move the turtle in PERLA. Two classes: **movement** (`mover`) and **rest** (`reposo`). The person sits, with the forearm on the table and the palm up.

**Evidence:** `PROTOCOL.md`, `figures/placement_S01.jpg`.

### 3. Trial and cue timing
| Window | Seconds | What the person sees in the app |
|---|---|---|
| Rest before | 0 to 4 | Reposo |
| Warning cue | 4 to 5 | Prepárate (yellow, beep) |
| Action window | 5 to 8 | CONTRACCIÓN SOSTENIDA (green, beep) |
| Rest between trials | 8 to 11 | Reposo (beep) |

One recording holds 5 trials, so it lasts 55 s. The app shows the cue from the count of received samples, so the label in the file and the cue on the screen use the same clock.

**Evidence:** `cue/cue-video.mp4`, the columns `rest_s`, `warning_s`, `move_s`, `between_s` of `data/metadata.csv`, the columns `label` and `trial` of each file in `data/raw/`, `figures/one_recording_marked.png`.

### 4. Sessions
1 person. 6 sessions on 3 different days: 19 November 2026 (S01, S02), 20 November (S03, S04) and 21 November (S05, S06). Every session starts with new electrodes, placed again from zero. Each session has 4 recordings, with one minute of pause between recordings.

**Evidence:** the columns `participant`, `session` and `date` of `data/metadata.csv`, one photo per session in `figures/`.

### 5. Cleaning
Filters: the analog band-pass and notch of the PERLA circuit, then a digital notch at 60 Hz (the power line in Mexico), a high-pass at 20 Hz and a low-pass at 300 Hz in the ESP32. The type, order and limits of each filter, with their source, are in `PROTOCOL.md`. The upper limit, 300 Hz, is below half of our sampling rate (500 Hz).

Rule to reject a trial, written before we looked at any score: reject it if one sample of `raw_mV` sits at the limit of the converter (≤ 20 mV or ≥ 3050 mV), or if more than 1 % of its samples are missing. Samples lost over Bluetooth stay as empty cells, never as zeros.

Result: 0 of 120 trials rejected. 120 remain. The raw files are untouched.

**Evidence:** `QUALITY-REPORT.md`, `code/check_quality.py`, the columns `trials_rejected` and `notes` of `data/metadata.csv`.

### 6. Fair split
Training: sessions S01 to S04, 80 trials (2240 windows of 250 ms). Test: sessions S05 and S06, 40 trials (1120 windows of 250 ms), recorded on another day with new electrodes. The model never sees these two sessions in training. We do not use a random split: `code/train_model.py` reads the column `set` of `data/metadata.csv` and takes whole sessions for each set. To choose the model it uses only S01 to S04 ("leave one session out"), and it opens S05 and S06 only once, at the end. We do not cut windows of one recording into both sets.

Limit: the model is built and tested on one adult and one movement. We do not claim that it works for other people, and not for the children of PERLA.

**Evidence:** the column `set` of `data/metadata.csv`, `code/train_model.py`, `results/selection.md` and `results/test_result.md`.

### 7. Features and model
We do all the machine learning with our own Python code in VS Code (`code/`), not with Edge Impulse, so every step is a few lines we can read and every change is one commit with its new results.

The signal `emg_mV` is cut into windows of 250 ms. Each window gives two features: the root mean square (RMS) and the waveform length (WL). We compare three models on the training sessions only, with "leave one session out" (train on three of S01 to S04, score on the fourth), and we score them with balanced accuracy, because there are more rest windows than movement windows:

| Model | Mean balanced accuracy (S01 to S04) |
|---|---|
| One threshold on the RMS | **83.7 %** |
| Logistic regression | 81.9 % |
| Small neural network (1 hidden layer of 8) | 83.5 % |

The three are close, so we keep the simplest one: the RMS threshold (37.2 mV). We then opened S05 and S06 once:

| | Value |
|---|---|
| Accuracy | **82.8 %** (S05 83.9 %, S06 81.6 %) |
| Balanced accuracy | 82.0 % |
| Rest windows right | 560 of 640 |
| Movement windows right | 367 of 480 |

Most errors are movement windows called rest, at the start and the end of each contraction. All models drop to about 70 % when S04 is left out, the session with the most noise at rest.

To repeat our numbers: `pip install numpy scikit-learn matplotlib`, then `python code/train_model.py` (model choice) and `python code/train_model.py --test threshold` (the one test).

**Evidence:** `DECISIONS.md`, `figures/two_features.png`, `results/selection.md`, `results/test_result.md`.

### 8. The model on the ESP32 and the live test
`code/train_model.py --test` writes the chosen model as plain C in `firmware/emg_model/emg_model.h` (TinyML, no library): `emg_features()` computes the RMS and the WL of a window and `emg_model_predict()` answers 1 (mover) or 0 (reposo). On the training windows the C math gives the same answer as Python in 100 % of the windows. The sketch `firmware/EMG_Modelo/` runs the model on the ESP32 of the EMG circuit: the same filters as `EMG_Captura_BLE` (so the model sees the signal it was trained on), one window of 250 ms, `emg_features()` and `emg_model_predict()` on the board. The built-in LED turns on when the model says mover, and the Serial Monitor prints each answer. It also sends the RMS envelope and the answer by ESP-NOW to the whale monitor (the WT32-SC01 Plus screen of PERLA), so the whale and the turtle keep working. After a new training, copy `firmware/emg_model/emg_model.h` into `firmware/EMG_Modelo/` again.

Live test, 23 November 2026, on member M02 (P01, the person of the dataset), two days after the last session and with new electrodes. In this test the whale monitor decided the contraction with the same kind of rule (RMS above a threshold), with the threshold set for the person by its calibration: each time the person contracted the forearm, the turtle moved, almost every time, and it stayed still at rest.

**Evidence:** `firmware/emg_model/emg_model.h`, `firmware/EMG_Modelo/`, the live test video (submitted in Canvas).

**Final live test of the model (app).** The ESP32 runs `firmware/EMG_Modelo_BLE`: every 250 ms it computes the RMS,
applies the model on the board and sends the decision by Bluetooth to the app Captura ML (card *Prueba del modelo en
vivo*, see `APP.md`). The app repeats the protocol of the dataset with beeps and scores each decision against the
phase, with the same rule as in training (only windows completely inside a rest or a contraction). Done on member M02
(P01).

**Video of the live test:** https://youtu.be/4UGfItZuQ5c

**Evidence:** `firmware/EMG_Modelo_BLE/`, `APP.md`, the [video of the live test](https://youtu.be/4UGfItZuQ5c).

## Individual part (final delivery)
Each member uploads the evidence of the live test to a cloud platform and writes a short report with technical
terms. The guide, the facts we all use and a glossary (English → Spanish) are in [`individual/README.md`](individual/README.md).

## What comes next
Save one record per session in Firebase Cloud Firestore (see `DECISIONS.md`, part 9). Our decisions about the tool, the features, the model and the route are in `DECISIONS.md`. The rationale of each member is in `rationale/`, and a screenshot of each member's AI tool is in `ai-tools/`.

## How to repeat our recording
Read `PROTOCOL.md`. Load `firmware/EMG_Captura_BLE` on the ESP32, open the app [Captura ML](https://vicbelar.github.io/Machine-Learning-APP/) in Chrome (how to use it: `APP.md`), and use the same protocol values. It is enough to record the same way without asking us.

## Files

| Path | What it holds |
|---|---|
| `data/raw/P01_Sxx_Ryy.csv` | one recording: `time_ms`, `raw_mV`, `emg_mV`, `label` (reposo, aviso, mover, entre), `trial` |
| `data/metadata.csv` | one row per recording, see `DATA-DICTIONARY.md` |
| `ml_data_divided/` | two files per kept trial, one `reposo.*` and one `mover.*` segment, already divided by session into `training/` (S01 to S04, 160 files) and `testing/` (S05 and S06, 80 files); `code/train_model.py` reads `data/raw/` directly and cuts its own 250 ms windows, so this folder is only to look at the segments |
| `QUALITY-REPORT.md` | rejected trials and the reason, noise at rest and in movement |
| `code/check_quality.py` | checks the rule again from `data/raw/`, without the app |
| `code/make_figures.py` | makes `figures/one_recording_marked.png` and `figures/two_features.png` from `data/raw/` (training sessions only) |
| `code/train_model.py` | compares the three models of `DECISIONS.md` on the training sessions (`results/selection.md`); with `--test`, opens S05 and S06 once and writes the model in C for the ESP32 |
| `results/` | `selection.md` (model choice, training only) and `test_result.md` (the one test on S05 and S06: 82.8 % right) |
| `firmware/emg_model/emg_model.h` | the chosen model (RMS threshold) in C for the ESP32 |
| `firmware/EMG_Modelo_BLE/` | the live test: the ESP32 runs the model every 250 ms, lights its LED on a contraction and sends each decision to the app (see `APP.md`) |
| `index.html`, `app.js`, `style.css`, `APP.md` | the recording app Captura ML and how to use it |
| `firmware/EMG_Captura_BLE/` | the ESP32 code that reads the EMG and sends it to the app (to record the dataset) |
| `firmware/EMG_Modelo/` | the ESP32 code that runs the model on the board (`emg_model.h`) and sends its answer to the whale monitor |
| `cue/`, `figures/` | cue video, electrode photos (no faces), figures |
| `individual/` | the individual part of the final delivery: guide, facts and glossary |

## Versions
Two versions are marked on GitHub: **v0-first** and **v1-report**. See `CHANGELOG.md`.

## Where we searched
- Merletti R. *Standards for Reporting EMG Data*. ISEK, 1999. And Merletti R, Cerone GL. Tutorial: surface EMG detection, conditioning and pre-processing: best practices. *J Electromyogr Kinesiol* 54:102440, 2020. https://doi.org/10.1016/j.jelekin.2020.102440
- Hermens HJ and others. Development of recommendations for SEMG sensors and sensor placement procedures. *J Electromyogr Kinesiol* 10(5):361–374, 2000. https://doi.org/10.1016/S1050-6411(00)00027-4
- Hudgins B, Parker P, Scott RN. A new strategy for multifunction myoelectric control. *IEEE Trans Biomed Eng* 40(1):82–94, 1993. https://doi.org/10.1109/10.204774
- Phinyomark A, Phukpattaranont P, Limsakul C. Feature reduction and selection for EMG signal classification. *Expert Syst Appl* 39(8):7420–7431, 2012. https://doi.org/10.1016/j.eswa.2012.01.102
- scikit-learn user guide. https://scikit-learn.org/stable/user_guide.html
- Riascos Salas J, Molinas M, Lotte F. Machine learning methods for BCI: challenges, pitfalls and promises. ESANN 2024. https://www.esann.org/sites/default/files/proceedings/2024/ES2024-4.pdf
- Wilson G and others. Good enough practices in scientific computing. *PLOS Comput Biol* 13(6):e1005510, 2017. https://doi.org/10.1371/journal.pcbi.1005510
