using System.IO;
using Gearbound.Core;
using NUnit.Framework;

namespace Gearbound.Tests
{
    public sealed class CombatCriticalTests
    {
        [Test]
        public void CombatCriticalTuningMatchesSharedGearRules()
        {
            var dir = new DirectoryInfo(Directory.GetCurrentDirectory());
            while (dir != null && !Directory.Exists(Path.Combine(dir.FullName, "shared"))) dir = dir.Parent;
            Assert.IsNotNull(dir);
            var rules = SharedDataLoader.LoadCombatRules(File.ReadAllText(Path.Combine(dir.FullName, "shared", "configs", "gear_rules.json")));
            var simulation = SharedJson.Obj(SharedJson.Obj(SharedJson.Parse(File.ReadAllText(Path.Combine(dir.FullName, "shared", "configs", "gear_rules.json"))), "rules")["simulation"], "simulation");
            Assert.AreEqual(SharedJson.Int(simulation, "criticalChancePercent"), rules.CriticalChancePercent);
            Assert.AreEqual(SharedJson.Int(simulation, "criticalDamageMultiplier"), rules.CriticalDamageMultiplier);
        }

        [Test]
        public void StableIdSeedMatchesDartFNVAndFmixRule()
        {
            Assert.AreEqual(2680330610u, SeededRandom.SeedFromStableId("wave-copperwash-01"));
        }

        [Test]
        public void CriticalRollsResolveInTargetThenAttackerOrder()
        {
            var combat = new CombatSimulation(rules: new CombatRules(10, 2), randomSeed: 42u);
            combat.Add(new Combatant(1, CombatFaction.Friendly, 1, 1000, 100, 0, 10, 100, 0, 10));
            combat.Add(new Combatant(2, CombatFaction.Enemy, 1, 1000, 100, 0, 5, 100, 0, 10));

            combat.Tick();

            CollectionAssert.AreEqual(new[] { (2, 1) }, combat.LastCriticalHits);
            Assert.AreEqual(90, combat.Combatants[0].Health);
            Assert.AreEqual(90, combat.Combatants[1].Health);
            Assert.AreEqual(2, combat.RandomDraws);
        }

        [Test]
        public void DisabledCriticalsDoNotConsumeRandomDraws()
        {
            var combat = new CombatSimulation(randomSeed: 42u);
            combat.Add(new Combatant(1, CombatFaction.Friendly, 1, 1000, 100, 0, 10, 100, 0, 10));
            combat.Add(new Combatant(2, CombatFaction.Enemy, 1, 1000, 100, 0, 5, 100, 0, 10));

            combat.Tick();

            Assert.IsEmpty(combat.LastCriticalHits);
            Assert.AreEqual(95, combat.Combatants[0].Health);
            Assert.AreEqual(90, combat.Combatants[1].Health);
            Assert.AreEqual(0, combat.RandomDraws);
        }
    }
}
