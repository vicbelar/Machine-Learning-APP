**Victoria**

**Individual Report – Live Testing of the EMG Model**

For this activity, we developed and tested a classification model to distinguish between muscle contraction and rest using surface electromyography (sEMG). The main goal was to verify that the model could work in real time on an ESP32.

We used a dataset of 120 trials recorded from one participant during six sessions. The signal was acquired at 1000 Hz and processed using digital filters to reduce noise. Three classification models were compared: logistic regression, a small neural network, and an RMS threshold classifier. The last one was selected because it achieved the highest mean balanced accuracy during cross-validation (83.7%) and required fewer computational resources.

During the live test, the ESP32 processed the EMG signal in windows of 250 ms. When the root mean square (RMS) exceeded 37.2 mV, the system detected a muscle contraction. The predictions were sent to the application through Bluetooth Low Energy (BLE).

The offline test showed an accuracy of 82.8%. The live demonstration allowed us to observe how the model responds to actual muscle activity.

One important limitation is that the model was trained using data from only one person. Electrode placement and differences in muscle activation could affect its performance. In the future, it would be useful to collect data from more participants.

**Video evidence:** https://youtu.be/4UGfItZuQ5c

---

**Daniela**

**Individual Report – Real-Time Muscle Activity Detection**

In this activity, we tested whether an EMG signal could be used to identify voluntary muscle contractions automatically. The system receives electrical signals from the forearm muscles and classifies them into two categories: contraction and rest.

To prepare the signal, we used a 60 Hz notch filter, a 20 Hz high-pass filter, and a 300 Hz low-pass filter. The signal was divided into segments of 250 ms, and two features were calculated: root mean square (RMS) and waveform length (WL).

Although different classification methods were evaluated, the final model only uses the RMS feature. If the RMS value is above 37.2 mV, the system identifies a contraction.

For the live test, the participant followed audio instructions indicating when to contract and relax the muscles. These instructions provided the ground truth for comparing the expected activity with the model predictions. The ESP32 performed the classification and communicated the results to the application.

Before the live demonstration, the model was evaluated using two sessions that were not included in training. It obtained an accuracy of 82.8% and a balanced accuracy of 82.0%.

This activity helped me understand the importance of signal quality and feature extraction when working with physiological signals. It also showed why testing a model with real measurements is important.

**Video evidence:** https://youtu.be/4UGfItZuQ5c

---

**Lupita**

**Individual Report – Implementation of a Machine Learning Model on ESP32**

An important part of this project was implementing a classification model directly on a microcontroller instead of depending on a computer to process the data.

The model was developed using Python and scikit-learn. The dataset consisted of 24 recordings obtained from one participant over three different days. After comparing three models, the RMS threshold classifier was selected and exported to C for its implementation on the ESP32.

This classifier works with a simple decision rule. Every 250 ms, the microcontroller calculates the root mean square (RMS) of the filtered surface EMG signal. Values above 37.2 mV are classified as muscle contractions, while the remaining values are classified as rest.

The embedded implementation produced the same predictions as the original Python model for 100% of the offline test windows. This confirms that the model was correctly transferred to the microcontroller, although it does not mean that all classifications were correct. The actual offline classification accuracy was 82.8%.

During the live test, the results were transmitted wirelessly to an application using Bluetooth Low Energy (BLE), allowing us to monitor the predictions.

The main advantage of this approach is that it requires little computational power and can operate directly on a portable device. This type of implementation could be useful in rehabilitation systems controlled by muscle activity.

**Video evidence:** https://youtu.be/4UGfItZuQ5c

---

**Suyoung**

**Individual Report – Evaluation of an EMG Classification System**

The purpose of the live demonstration was to evaluate how a previously trained classification model works with new EMG measurements.

The complete dataset included 120 trials divided into six recording sessions. Four sessions were used for model development and validation, while the remaining two sessions were reserved for offline testing. This separation was important because the model needed to be evaluated using data that it had not seen during training.

The selected classifier uses a threshold of 37.2 mV based on the root mean square (RMS) of the surface EMG signal. It runs on an ESP32 and generates a prediction every 250 ms.

For the live evaluation, the participant alternated between rest and muscle contraction. Only signal windows that were completely inside these periods were considered for evaluation. The application was designed to calculate accuracy, balanced accuracy, sensitivity, and specificity.

In the offline evaluation, the model correctly classified 560 out of 640 rest windows and 367 out of 480 contraction windows. This resulted in an overall accuracy of 82.8%. The model was better at recognizing rest than muscle contractions.

The live test was important because EMG signals can change between recording sessions. Factors such as electrode position and contraction intensity may influence the predictions. Testing with additional participants and adjusting the threshold for each user could improve the system in future applications.

**Video evidence:** https://youtu.be/4UGfItZuQ5c