<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="pl_PL">
<context>
    <name>Form</name>
    <message>
        <source>Tracker settings</source>
        <translation>Ustawienia trackera</translation>
    </message>
    <message>
        <source>Diagonal FOV</source>
        <translation>Przekątne pole widzenia</translation>
    </message>
    <message>
        <source>Camera settings</source>
        <translation>Ustawienia kamery</translation>
    </message>
    <message>
        <source>Frames per second</source>
        <translation>Klatki na sekundę</translation>
    </message>
    <message>
        <source>Camera name</source>
        <translation>Nazwa kamery</translation>
    </message>
    <message>
        <source>Camera Configuration</source>
        <translation>Konfiguracja kamery</translation>
    </message>
    <message>
        <source>Head Center Offset</source>
        <translation>Przesunięcie środka głowy</translation>
    </message>
    <message>
        <source> mm</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Use only yaw and pitch while calibrating.
Don&apos;t roll or change position.</source>
        <translation>Podczas kalibracji używaj tylko yaw i pitch.
Nie przechylaj głowy (roll) ani nie zmieniaj pozycji.</translation>
    </message>
    <message>
        <source>Start calibration</source>
        <translation>Rozpocznij kalibrację</translation>
    </message>
    <message>
        <source>Right</source>
        <translation>Prawo</translation>
    </message>
    <message>
        <source>Forward</source>
        <translation>Do przodu</translation>
    </message>
    <message>
        <source>Up</source>
        <translation>Góra</translation>
    </message>
    <message>
        <source>Face Crop Options:</source>
        <translation>Opcje kadrowania twarzy:</translation>
    </message>
    <message>
        <source>MJPEG</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Tuning / Debug</source>
        <translation>Strojenie / debugowanie</translation>
    </message>
    <message>
        <source>Thread Count</source>
        <translation>Liczba wątków</translation>
    </message>
    <message>
        <source>Resolution</source>
        <translation>Rozdzielczość</translation>
    </message>
    <message>
        <source>Field of view. Needed to transform the pose to world coordinates.</source>
        <translation>Pole widzenia. Potrzebne do przeliczenia położenia na współrzędne świata.</translation>
    </message>
    <message>
        <source>Requested video frame rate. Actual setting may not be supported by the camera.</source>
        <translation>Żądana liczba klatek wideo. Kamera może nie obsługiwać tego ustawienia.</translation>
    </message>
    <message>
        <source>The requested resolution for cases where the camera delivers maximum frame rate only for a particular resolution. The image may still be downscaled to the internal resolution.</source>
        <translation>Żądana rozdzielczość, dla kamer, które osiągają maksymalną liczbę klatek tylko w określonej rozdzielczości. Obraz może i tak zostać zmniejszony do rozdzielczości wewnętrznej.</translation>
    </message>
    <message>
        <source>Number of threads. Can be used to balance the CPU load between the game and the tracker.</source>
        <translation>Liczba wątków. Pozwala rozłożyć obciążenie procesora między grę a tracker.</translation>
    </message>
    <message>
        <source>Show the image patch that the pose estimation model sees.</source>
        <translation>Pokaż fragment obrazu, który widzi model oszacowania położenia.</translation>
    </message>
    <message>
        <source>Amount of smoothing of the face region coordinates. Can help stabilize the pose.</source>
        <translation>Stopień wygładzania współrzędnych obszaru twarzy. Może pomóc ustabilizować położenie.</translation>
    </message>
    <message>
        <source>Internal Noise Filter</source>
        <translation>Wewnętrzny filtr szumu</translation>
    </message>
    <message>
        <source>Zoom factor for the face region. Applied before the patch is fed into the pose estimation model. There is a sweet spot near 1.</source>
        <translation>Współczynnik powiększenia obszaru twarzy. Stosowany, zanim fragment obrazu trafi do modelu oszacowania położenia. Najlepsze wyniki daje wartość w pobliżu 1.</translation>
    </message>
    <message>
        <source>Smoothing Alpha</source>
        <translation>Alfa wygładzania</translation>
    </message>
    <message>
        <source>Show</source>
        <translation>Pokaż</translation>
    </message>
    <message>
        <source>Zoom</source>
        <translation>Przybliżenie</translation>
    </message>
    <message>
        <source>Select Pose Net ONNX</source>
        <translation>Wybierz sieć ONNX do oszacowania położenia</translation>
    </message>
    <message>
        <source>&lt;the pose net file&gt;</source>
        <translation>&lt;plik sieci&gt;</translation>
    </message>
    <message>
        <source>Select the pose network. Changes take affect on the next tracker start</source>
        <translation>Wybierz sieć do oszacowania położenia. Zmiany zadziałają przy następnym uruchomieniu trackera</translation>
    </message>
</context>
<context>
    <name>neuralnet_tracker_ns::NeuralNetDialog</name>
    <message>
        <source>Default</source>
        <translation>Domyślne</translation>
    </message>
    <message>
        <source>Tracker Offline</source>
        <translation>Tracker wyłączony</translation>
    </message>
    <message>
        <source>%1x%2 @ %3 FPS / Inference: %4 ms</source>
        <translation>%1x%2 @ %3 kl./s / Obliczenia sieci: %4 ms</translation>
    </message>
    <message>
        <source>%1 yaw samples. Yaw more to %2 samples for stable calibration.</source>
        <translation>Próbki yaw: %1. Obracaj głową dalej, do %2 próbek, aby kalibracja była stabilna.</translation>
    </message>
    <message>
        <source>%1 pitch samples. Pitch more to %2 samples for stable calibration.</source>
        <translation>Próbki pitch: %1. Kiwaj głową dalej, do %2 próbek, aby kalibracja była stabilna.</translation>
    </message>
    <message>
        <source>%1 samples. Over %2, good!</source>
        <translation>Próbek: %1. Ponad %2, dobrze!</translation>
    </message>
    <message>
        <source>Stop calibration</source>
        <translation>Zatrzymaj kalibrację</translation>
    </message>
    <message>
        <source>Start calibration</source>
        <translation>Rozpocznij kalibrację</translation>
    </message>
    <message>
        <source>Select Pose Net ONNX</source>
        <translation>Wybierz sieć ONNX do oszacowania położenia</translation>
    </message>
    <message>
        <source>ONNX Files (*.onnx)</source>
        <translation>Pliki ONNX (*.onnx)</translation>
    </message>
</context>
</TS>
