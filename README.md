Весь проєкт - навайбкожена для тесту fable 5 модель нейрону іжікевича без зв'язків з упором на швидкодію на RP2040. 

Ручної роботи тут тільки цей README та "кураторство напрямком", себто sloperator

Я не впевнений ані в правильності бенчмарків, ані в правильності коду, але воно якось працює

Єдиний md файл (крім цього) в репозиторії - це нейронний звіт fable 5 про всі засоби оптимізації коду під RP2040 (Pico SDK) на основі даташита та SDK review 

тут очікується pico-sdk директорія, в репо її немає по зрозумілих причинах, але якщо плануєте працювати з цим - після клонування додайте SDK прямо в корінь проєкту

для збірки використовується cmake

запуск:
```bash
sudo apt install cmake build-essential gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib

git clone https://github.com/raspberrypi/pico-sdk.git

cd pico-sdk
git submodule update --init
cd ..

export PICO_SDK_PATH=/your/path/to/pico-sdk

cp pico-sdk/external/pico_sdk_import.cmake .

mkdir build && cd build
cmake ..
make -j4
```

потім `build/izhikevich.uf2` закидуємо як файл на "флешку" RP2040. після перезапуску бачимо результат завдяки:

```bash
screen /dev/ttyACM0 115200
```
(у вас може бути інший порт, особливо якщо ви на вінді, там порти мають вид COM{число}, наприклад COM0 або COM13)


Друга версія має в собі 1 єдиний нейрон, результат якого спайкає на вбудований світлодіод RP2040-Tiny Rev1.1 від Waveshare (на ній відбувались експерименти)

струм підігнано так щоб нейрон то спайкав, то вчухав, щоби було відчуття якогось двіжа всередині
