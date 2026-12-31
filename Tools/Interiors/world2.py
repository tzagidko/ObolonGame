"""All places of stage 2. Importing it runs the generators in a fixed order; bake.py writes the result, m_facades.py takes the models."""
from place import *
import houses, residences, plaza, market, district, insides, loot, noise, stage3, yard, pryrichna, quarter, kiosk
kiosk.lot(); insides.insides(); stage3.warehouse(); district.neighbours(); district.belt(); district.small(); loot.loot(); stage3.objects(); yard.yard(); noise.noise(); pryrichna.build(); quarter.houses(); kiosk.build()
