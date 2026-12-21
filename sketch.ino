{
  "version": 1,
  "author": "Nikhita R",
  "editor": "wokwi",
  "parts": [
    { "type": "board-esp32-devkit-c-v4", "id": "esp", "top": -86.4, "left": 14.44, "attrs": {} },
    { "type": "wokwi-potentiometer", "id": "pot1", "top": -116.5, "left": -96.2, "attrs": {} },
    { "type": "wokwi-potentiometer", "id": "pot2", "top": 27.5, "left": -96.2, "attrs": {} },
    {
      "type": "board-ssd1306",
      "id": "oled1",
      "top": -54.46,
      "left": 134.63,
      "attrs": { "i2cAddress": "0x3c" }
    },
    { "type": "wokwi-led", "id": "led1", "top": -109.2, "left": 263, "attrs": { "color": "red" } },
    {
      "type": "wokwi-buzzer",
      "id": "bz1",
      "top": -208.8,
      "left": 213,
      "attrs": { "volume": "0.1" }
    },
    {
      "type": "wokwi-resistor",
      "id": "r1",
      "top": 14.4,
      "left": 268.25,
      "rotate": 90,
      "attrs": { "value": "220" }
    },
    { "type": "wokwi-dht22", "id": "dht1", "top": 77.1, "left": 148.2, "attrs": {} },
    { "type": "wokwi-potentiometer", "id": "pot3", "top": -49.3, "left": -201.8, "attrs": {} },
    {
      "type": "wokwi-pushbutton",
      "id": "btn1",
      "top": -185.8,
      "left": 38.4,
      "attrs": { "color": "green", "xray": "1" }
    },
    {
      "type": "wokwi-servo",
      "id": "servo1",
      "top": -68.2,
      "left": -334.2,
      "rotate": 270,
      "attrs": {}
    },
    { "type": "wokwi-potentiometer", "id": "pot4", "top": -183.7, "left": -211.4, "attrs": {} },
    {
      "type": "wokwi-pushbutton",
      "id": "btn2",
      "top": 169.4,
      "left": -57.6,
      "attrs": { "color": "blue", "xray": "1" }
    },
    {
      "type": "wokwi-pushbutton",
      "id": "btn3",
      "top": 169.4,
      "left": -153.6,
      "attrs": { "color": "blue", "xray": "1" }
    },
    {
      "type": "wokwi-pushbutton",
      "id": "btn4",
      "top": 169.4,
      "left": -249.6,
      "attrs": { "color": "blue", "xray": "1" }
    },
    {
      "type": "wokwi-pushbutton",
      "id": "btn5",
      "top": 169.4,
      "left": -336,
      "attrs": { "color": "red", "xray": "1" }
    },
    { "type": "wokwi-potentiometer", "id": "pot5", "top": -279.7, "left": -125, "attrs": {} },
    {
      "type": "wokwi-pushbutton",
      "id": "btn6",
      "top": -301,
      "left": 48,
      "attrs": { "color": "yellow", "xray": "1" }
    },
    {
      "type": "wokwi-pushbutton",
      "id": "btn7",
      "top": -301,
      "left": 144,
      "attrs": { "color": "yellow", "xray": "1" }
    }
  ],
  "connections": [
    [ "esp:TX", "$serialMonitor:RX", "", [] ],
    [ "esp:RX", "$serialMonitor:TX", "", [] ],
    [ "pot1:VCC", "esp:3V3", "red", [ "v19.2", "h28", "v0", "h0", "v0" ] ],
    [ "pot1:SIG", "esp:34", "green", [ "v28.8", "h66.8" ] ],
    [ "pot1:GND", "esp:GND.1", "black", [ "v48", "h48", "v0", "h9.6", "v0" ] ],
    [ "pot2:GND", "esp:GND.1", "black", [ "v19.2", "h48", "v-48", "h9.6" ] ],
    [ "pot2:VCC", "esp:3V3", "red", [ "v38.4", "h37.6", "v0" ] ],
    [ "pot2:SIG", "esp:35", "green", [ "v48", "h47.6", "v0", "h9.6", "v0" ] ],
    [ "esp:GND.2", "oled1:GND", "black", [ "v-9.6", "h57.6", "v0", "h0", "v0" ] ],
    [
      "esp:3V3",
      "oled1:VCC",
      "red",
      [ "h0.15", "v-76.8", "h0", "v0", "h0", "v0", "h0", "v0", "h153.6", "v0", "h0", "v0", "h0" ]
    ],
    [ "esp:22", "oled1:SCL", "green", [ "h9.6", "v-67.2", "h0" ] ],
    [ "esp:21", "oled1:SDA", "green", [ "h19.2", "v-67.2", "h76.8", "v0", "h0" ] ],
    [ "bz1:2", "esp:19", "gold", [ "v172.8", "h-125.2", "v-38.4" ] ],
    [ "bz1:1", "esp:GND.3", "gold", [ "v38.4", "h-115.2", "v86.4" ] ],
    [ "led1:A", "r1:1", "purple", [ "v0", "h19.2", "v-9.6" ] ],
    [ "esp:18", "r1:2", "purple", [ "h19.2", "v38.4", "h172.8" ] ],
    [ "led1:C", "esp:GND.1", "purple", [ "v134.4", "h-153.2", "v67.2", "h-134.4", "v-67.2" ] ],
    [ "dht1:SDA", "esp:4", "blue", [ "v38.4", "h-47.9", "v0" ] ],
    [ "dht1:GND", "esp:GND.2", "blue", [ "v19.2", "h163.2", "v-441.6", "h-19.2" ] ],
    [ "pot3:VCC", "esp:3V3", "red", [ "v28.8", "h37.6", "v-192", "h9.6" ] ],
    [ "pot3:GND", "esp:GND.1", "black", [ "v96", "h153.6", "v-48" ] ],
    [ "pot3:SIG", "esp:32", "green", [ "v48", "h57.2", "v-48" ] ],
    [ "btn1:1.r", "esp:23", "cyan", [ "v-9.6", "h19.4", "v57.6", "h-9.6" ] ],
    [ "btn1:2.r", "esp:GND.2", "cyan", [ "h9.8", "v96.2" ] ],
    [ "servo1:PWM", "esp:25", "green", [ "v9.6", "h115.4", "v0", "h0", "v-57.6" ] ],
    [ "servo1:V+", "esp:5V", "red", [ "v38.4", "h259.3" ] ],
    [ "servo1:GND", "esp:GND.1", "black", [ "v28.8", "h230.4", "v-38.4" ] ],
    [ "pot4:VCC", "esp:3V3", "red", [ "v19.2", "h47.2", "v-48", "h144", "v0" ] ],
    [ "pot4:GND", "esp:GND.1", "black", [ "v38.4", "h-28.8", "v182.4", "h192", "v-38.4" ] ],
    [ "pot4:SIG", "esp:33", "green", [ "v57.6", "h47.6", "v67.2", "h28.8" ] ],
    [
      "dht1:VCC",
      "esp:3V3",
      "blue",
      [ "v19.2", "h-76.8", "v-67.2", "h-393.6", "v-336", "h307.2", "v124.8" ]
    ],
    [ "btn2:1.r", "esp:26", "yellow", [ "v-9.6", "h0.2", "v-144" ] ],
    [ "btn2:2.r", "esp:GND.1", "yellow", [ "h0.2", "v-134.2" ] ],
    [ "btn3:1.r", "esp:27", "violet", [ "v-19.2", "h96.2", "v-124.8" ] ],
    [ "btn3:2.r", "esp:GND.1", "violet", [ "h9.8", "v-38.2", "h86.4", "v-96" ] ],
    [ "btn4:1.r", "esp:14", "cyan", [ "v-28.8", "h192.2", "v-105.6", "h-19.2" ] ],
    [ "btn4:2.r", "esp:GND.1", "cyan", [ "h9.8", "v-57.4", "h172.8", "v-76.8" ] ],
    [ "btn5:1.r", "esp:13", "purple", [ "v-57.6", "h269", "v-48" ] ],
    [ "btn5:2.r", "esp:GND.1", "purple", [ "h9.8", "v-95.8", "h240", "v-38.4", "h9.6" ] ],
    [ "pot5:VCC", "esp:3V3", "red", [ "v48", "h56.8", "v105.6", "h9.6" ] ],
    [
      "pot5:GND",
      "esp:GND.2",
      "black",
      [ "v28.8", "h48", "v-28.8", "h182.4", "v134.4", "h-9.6", "v19.2" ]
    ],
    [ "pot5:SIG", "esp:VP", "green", [ "v86.4", "h76.4", "v86.4" ] ],
    [ "btn6:1.r", "esp:16", "orange", [ "v0", "h9.8", "v326.4" ] ],
    [ "btn6:2.r", "esp:GND.3", "orange", [ "h9.8", "v0.2" ] ],
    [ "btn7:2.l", "esp:17", "#8f4814", [ "h-9.6", "v297.8" ] ],
    [ "btn7:1.l", "esp:GND.3", "#8f4814", [ "h-9.6", "v278.4" ] ]
  ],
  "dependencies": {}
}
