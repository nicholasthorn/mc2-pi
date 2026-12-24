# feat/train-car-names (2026-12-24)

The four train cars of `mods/trains` showed no name under the pointer: the
string tables have none for them. A ground vehicle type may now give its name
in words, `st DisplayName = "Locomotive"` in `[General]`
(`code/vehicle_name.h`, read in `GroundVehicle::init`), and the cars do
(Locomotive, Boxcar, Flat Car, Tank Car, from `scripts/make_train_models.py`).
A type with a `DescIndex` the table answers is named as before, and a type
with neither still shows nothing, so stock and Omnitech vehicles are
unchanged. English only. Not seen on screen: the rule is unit tested and the
train mission runs headless, but nobody has pointed at a car in a window.
