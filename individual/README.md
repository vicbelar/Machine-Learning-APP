# Individual part: live test evidence and short report

This folder is for the **individual** part of the final delivery.

What the professor asked (Mahdi):

> Once the functionality of the model built based on the dataset in GitHub is presented (live test), upload the
> evidence individually (using Microsoft Azure or a similar platform is recommended, but not necessary).
> For the short individual report of the activity, please use correct technical terms.

So each person delivers **two things**:

1. **Evidence** of the live test, uploaded to a cloud platform.
2. A **short report** (about one page) with correct technical terms.

**Video of the live test:** https://youtu.be/4UGfItZuQ5c

---

## 1. The live test

The model is the one of this repository: an **RMS threshold classifier** (RMS of 250 ms > 37.2 mV = contraction),
trained with `code/train_model.py` (scikit-learn) and exported to C (`firmware/emg_model/emg_model.h`).

**Official test (app):** the ESP32 of the EMG runs `firmware/EMG_Modelo_BLE` and sends every decision by Bluetooth
to the app Captura ML (card **Prueba del modelo en vivo**, see `APP.md`).

1. **Iniciar prueba guiada** repeats the protocol of the dataset with beeps: rest 4 s, warning 1 s, contraction 3 s,
   rest 3 s, for 5, 10 or 15 trials.
2. The ESP32 decides every 250 ms (inference on the device). The phase of the protocol is the **ground truth**.
3. As in training, only windows that fall completely inside a rest or a contraction phase are scored.
4. At the end the app shows the result and gives two files: **CSV** (every window: phase, expected class, model
   answer, RMS) and **Reporte** (summary).

Results of the app:

| In the app / report | Meaning |
|---|---|
| Correct (% de aciertos) | Accuracy: scored windows where the model was right |
| Balanced accuracy | Mean of the accuracy of each class (rest and contraction) |
| Rest windows right | Specificity: rest windows called rest |
| Contraction windows right | Sensitivity: contraction windows called contraction |
| Samples lost over Bluetooth | Quality of the wireless link |

**Optional demo (PERLA screen):** the ESP32 runs `firmware/EMG_Modelo` and sends its answer by ESP-NOW to the whale
monitor. The green button **MODELO** opens the screen **PRUEBA DEL MODELO** (10 cycles of rest and contraction),
and the turtle and the bubbles move with the model. It saves its results in the Firestore of PERLA
(collection `pruebas_modelo`).

---

## 2. The evidence

| Evidence | Where | How |
|---|---|---|
| **CSV and report** of the live test | The browser where the test was done | Card *Prueba del modelo en vivo* → buttons **CSV** and **Reporte** |
| **Cloud** (individual upload) | Your OneDrive (Tec, Microsoft) or Google Drive, or Firestore | Upload the CSV, the report and the video. Share the link |
| **Video** of the live test | YouTube | https://youtu.be/4UGfItZuQ5c |
| **Offline result** to compare | `results/test_result.md` | Already in this repository |

Upload the CSV and the report to OneDrive or Google Drive. You can write:

> The evidence (CSV of every scored window and the summary report) was uploaded to Microsoft OneDrive, a cloud storage platform.

---

## 3. Facts everybody can use

| Fact | Value | Source |
|---|---|---|
| Dataset | 1 person (P01), 6 sessions on 3 days, 120 trials, 24 recordings | `README.md`, `data/metadata.csv` |
| Signal | 1 channel of surface EMG, forearm flexors, 1000 Hz | `PROTOCOL.md` |
| Digital filters | Notch 60 Hz, high-pass 20 Hz, low-pass 300 Hz (IIR biquads) | `PROTOCOL.md` |
| Windows | 250 ms, no overlap | `code/train_model.py` |
| Features | RMS and waveform length (WL) | `code/train_model.py` |
| Models compared | RMS threshold, logistic regression, small neural network (MLP, 1 hidden layer of 8) | `results/selection.md` |
| Validation | Leave-one-session-out on S01 to S04 | `results/selection.md` |
| Mean balanced accuracy | Threshold 83.7 %, logistic regression 81.9 %, MLP 83.5 % | `results/selection.md` |
| Chosen model | RMS threshold, **37.2 mV** (simplest, best mean) | `results/selection.md` |
| Offline test (S05, S06, never seen) | **Accuracy 82.8 %**, balanced accuracy 82.0 % | `results/test_result.md` |
| Offline confusion matrix | rest: 560 of 640 right · movement: 367 of 480 right | `results/test_result.md` |
| On the ESP32 | Same answer as scikit-learn in 100 % of the windows | `results/test_result.md` |

Be careful:

- The model was trained with **one person** (P01, member M02) in **sessions** S01 to S04. Do not write "four subjects".
- The model uses **only the RMS**. WL is computed but the threshold model does not use it.
- If the live test was done on M02, it is the **same person** as the dataset: it tests a new day and new electrodes,
  not a new person.

---

## 4. Writing tips (English is our second language)

- **Short sentences.** One idea per sentence.
- **Numbers with units:** 250 ms, 37.2 mV, 1000 Hz, 82.8 %.
- **Keep the same term.** "Accuracy" and "precision" are different things.
- **Say what you did, what you saw, and why.**
- **Be honest with bad results.** A result that is explained well is worth more than a perfect number.
- **Compare live vs. offline** (82.8 %).

### Glossary (English → Spanish)

| English | Español | Meaning |
|---|---|---|
| surface EMG (sEMG) | electromiografía de superficie | Muscle signal measured with electrodes on the skin |
| sampling rate | frecuencia de muestreo | Samples per second (1000 Hz) |
| notch / high-pass / low-pass filter | filtro rechaza-banda / pasa-altas / pasa-bajas | Remove 60 Hz noise / slow movement / high-frequency noise |
| window | ventana | A piece of the signal (250 ms) |
| feature | característica | A number computed from a window (RMS, WL) |
| root mean square (RMS) | valor eficaz / RMS | How strong the signal is in a window |
| waveform length (WL) | longitud de forma de onda | Sum of the changes between samples |
| threshold classifier / decision stump | clasificador de umbral | Says *contraction* if RMS > threshold |
| training / test set | conjunto de entrenamiento / prueba | Data to learn / data to check, never seen before |
| leave-one-session-out | validación dejando una sesión fuera | Train on 3 sessions, test on the 4th, rotate |
| ground truth / label | referencia / etiqueta | The correct answer (the phase of the protocol) |
| confusion matrix | matriz de confusión | Table of right and wrong answers per class |
| true / false positive | verdadero / falso positivo | Said *contraction*, and it was / was not |
| accuracy | exactitud | Fraction of right answers |
| balanced accuracy | exactitud balanceada | Mean of the accuracy of each class |
| sensitivity (recall) | sensibilidad | Fraction of real contractions detected |
| specificity | especificidad | Fraction of real rest detected |
| latency | latencia | Time from the cue to the decision |
| on-device inference / edge computing | inferencia en el dispositivo | The model runs on the ESP32, not on a computer |
| wireless link (Bluetooth Low Energy, ESP-NOW) | enlace inalámbrico | How the ESP32 sends data |
| cloud storage / cloud database | almacenamiento / base de datos en la nube | OneDrive, Google Drive / Firestore |
| domain shift / generalization | cambio de dominio / generalización | The model works worse on data that is different from training |
| subject-specific calibration | calibración por sujeto | Adjust the threshold for each person |
