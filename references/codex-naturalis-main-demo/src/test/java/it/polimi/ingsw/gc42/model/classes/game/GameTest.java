package it.polimi.ingsw.gc42.model.classes.game;

import it.polimi.ingsw.gc42.model.classes.Deck;
import it.polimi.ingsw.gc42.model.classes.cards.*;
import it.polimi.ingsw.gc42.model.exceptions.IllegalPlacementException;
import org.junit.jupiter.api.Test;

import java.util.ArrayList;
import java.util.HashMap;

import static org.junit.jupiter.api.Assertions.*;

class GameTest {

    @Test
    void countPoints() throws IllegalPlacementException {
        Game game = new Game();

        Player p1 = new Player("P1");
        Player p2 = new Player("P2");
        Player p3 = new Player("P3");
        Player p4 = new Player("P4");

        p1.setToken(Token.BLUE);
        p2.setToken(Token.RED);
        p3.setToken(Token.GREEN);
        p4.setToken(Token.YELLOW);

        game.addPlayer(p1);
        game.addPlayer(p2);
        game.addPlayer(p3);
        game.addPlayer(p4);

        ArrayList<Card> resource = Deck.initDeck(CardType.RESOURCECARD).getCopy();
        ArrayList<Card> objective = Deck.initDeck(CardType.OBJECTIVECARD).getCopy();
        ArrayList<Card> starter = Deck.initDeck(CardType.STARTERCARD).getCopy();

        ObjectiveCard target = null;
        for (Card card : objective) {
            if (card.getId() == 87) {
                p1.setSecretObjective((ObjectiveCard) card);
            } else if (card.getId() == 88) {
                p2.setSecretObjective((ObjectiveCard) card);
            } else if (card.getId() == 89) {
                p3.setSecretObjective((ObjectiveCard) card);
            } else if (card.getId() == 90) {
                p4.setSecretObjective((ObjectiveCard) card);
            }
        }

        Card c = starter.getFirst();
        starter.remove(c);
        c.flip();
        p1.getPlayField().addCard((PlayableCard) c, 0, 0);

        c = starter.getFirst();
        starter.remove(c);
        c.flip();
        p2.getPlayField().addCard((PlayableCard) c, 0, 0);

        c = starter.getFirst();
        starter.remove(c);
        c.flip();
        p3.getPlayField().addCard((PlayableCard) c, 0, 0);

        c = starter.getFirst();
        starter.remove(c);
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 0);

        ArrayList<HashMap<String, String>> points = game.countPoints();
        assertEquals(0, Integer.valueOf(points.get(0).get("InitialPoints")));
        assertEquals(0, Integer.valueOf(points.get(0).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(0).get("CommonObjective1Points")));
        assertEquals(0, Integer.valueOf(points.get(0).get("CommonObjective2Points")));
        assertEquals(0, Integer.valueOf(points.get(1).get("InitialPoints")));
        assertEquals(0, Integer.valueOf(points.get(1).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(1).get("CommonObjective1Points")));
        assertEquals(0, Integer.valueOf(points.get(1).get("CommonObjective2Points")));
        assertEquals(0, Integer.valueOf(points.get(2).get("InitialPoints")));
        assertEquals(0, Integer.valueOf(points.get(2).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(2).get("CommonObjective1Points")));
        assertEquals(0, Integer.valueOf(points.get(2).get("CommonObjective2Points")));
        assertEquals(0, Integer.valueOf(points.get(3).get("InitialPoints")));
        assertEquals(0, Integer.valueOf(points.get(3).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(3).get("CommonObjective1Points")));
        assertEquals(0, Integer.valueOf(points.get(3).get("CommonObjective2Points")));

        c = null;
        boolean exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.FUNGI)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p1.getPlayField().addCard((PlayableCard) c, 1, 0);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.FUNGI)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p1.getPlayField().addCard((PlayableCard) c, 2, 0);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.FUNGI)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p1.getPlayField().addCard((PlayableCard) c, 3, 0);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.PLANT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p2.getPlayField().addCard((PlayableCard) c, 0, 1);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.PLANT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p2.getPlayField().addCard((PlayableCard) c, 0, 2);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.PLANT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p2.getPlayField().addCard((PlayableCard) c, 0, 3);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.ANIMAL)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p3.getPlayField().addCard((PlayableCard) c, 1, 0);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.ANIMAL)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p3.getPlayField().addCard((PlayableCard) c, 2, 0);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.ANIMAL)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p3.getPlayField().addCard((PlayableCard) c, 3, 0);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.INSECT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 1);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.INSECT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 2);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.INSECT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 3);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.PLANT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 4);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.PLANT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 5);

        exit = false;
        for (int i = 0; i < resource.size() && !exit; i++) {
            if (((PlayableCard) resource.get(i)).getKingdom().equals(KingdomResource.PLANT)) {
                c = (PlayableCard) resource.get(i);
                resource.remove(c);
                exit = true;
            }
        }
        c.flip();
        p4.getPlayField().addCard((PlayableCard) c, 0, 6);

        points = game.countPoints();
        assertEquals(0, Integer.valueOf(points.get(0).get("InitialPoints")));
        assertEquals(2, Integer.valueOf(points.get(0).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(1).get("InitialPoints")));
        assertEquals(2, Integer.valueOf(points.get(1).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(2).get("InitialPoints")));
        assertEquals(2, Integer.valueOf(points.get(2).get("SecretObjectivePoints")));
        assertEquals(0, Integer.valueOf(points.get(3).get("InitialPoints")));
        assertEquals(2, Integer.valueOf(points.get(3).get("SecretObjectivePoints")));
    }

    @Test
    void testCountPointsTieBreakerAndSharedVictory() throws IllegalPlacementException {
        Game game = new Game();
        // Force deterministic common objectives that won't interfere (high diagonal requirements)
        ObjectiveCard objRedDiag = new ObjectiveCard(901, new DiagonalPlacementObjective(2, KingdomResource.FUNGI, false, "DiagRed", ""), "", "");
        ObjectiveCard objPlantDiag = new ObjectiveCard(902, new DiagonalPlacementObjective(2, KingdomResource.PLANT, true, "DiagPlant", ""), "", "");
        ObjectiveCard objScroll2 = new ObjectiveCard(903, new ItemCountObjective(2, 2, Resource.SCROLL, "Scroll2", ""), "", "");
        game.getObjectivePlayingDeck().setSlot(objRedDiag, 1);
        game.getObjectivePlayingDeck().setSlot(objPlantDiag, 2);

        Player p1 = new Player("P1");
        Player p2 = new Player("P2");
        p1.setToken(Token.BLUE);
        p2.setToken(Token.RED);
        p1.setSecretObjective(objScroll2);
        p2.setSecretObjective(objScroll2);
        game.addPlayer(p1);
        game.addPlayer(p2);

        // P1 has 10 initial pts + 0 objective pts = 10 total (0 objectives completed)
        // P2 has 8 initial pts + 2 secret objective pts = 10 total (1 objective completed)
        p1.setPoints(10);
        p2.setPoints(8);
        CardSide twoScrolls = new CardSide(new Corner(Resource.SCROLL), new Corner(Resource.SCROLL), new Corner(), new Corner());
        CardSide empty = new CardSide(new Corner(), new Corner(), new Corner(), new Corner());
        p2.getPlayField().addCard(new ResourceCard(twoScrolls, empty, true, 3001, 0, 0, new ArrayList<>(), 0, "", "", KingdomResource.FUNGI), 0, 0);

        ArrayList<HashMap<String, String>> result = game.countPoints();
        assertEquals("false", result.get(0).get("IsWinner"));
        assertEquals("true", result.get(1).get("IsWinner"));

        // Now test true tie (same total points AND same completed objectives -> shared victory)
        Game tiedGame = new Game();
        tiedGame.getObjectivePlayingDeck().setSlot(objRedDiag, 1);
        tiedGame.getObjectivePlayingDeck().setSlot(objPlantDiag, 2);
        Player t1 = new Player("T1");
        Player t2 = new Player("T2");
        t1.setToken(Token.GREEN);
        t2.setToken(Token.YELLOW);
        t1.setSecretObjective(objScroll2);
        t2.setSecretObjective(objScroll2);
        tiedGame.addPlayer(t1);
        tiedGame.addPlayer(t2);
        t1.setPoints(12);
        t2.setPoints(12);

        ArrayList<HashMap<String, String>> tiedResult = tiedGame.countPoints();
        assertEquals("true", tiedResult.get(0).get("IsWinner"));
        assertEquals("true", tiedResult.get(1).get("IsWinner"));
    }
}