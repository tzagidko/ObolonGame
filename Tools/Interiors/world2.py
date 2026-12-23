"""All places of stage 2. Importing it runs the generators in a fixed order; bake.py writes the result, m_facades.py takes the models."""
from place import *
import houses, residences, plaza, market, district, insides, loot, noise
insides.insides(); district.neighbours(); district.belt(); district.small(); loot.loot(); noise.noise()
