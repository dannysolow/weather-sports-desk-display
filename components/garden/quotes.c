#include "garden.h"

/* Public-domain quotes (authors and works before 1929), one per day in this order.
 * Keep each under about 150 characters so it fits the screen at the smallest size.
 * Characters: ASCII plus ’ “ ” (the quote font has nothing else). */
const garden_quote_t k_garden_quotes[] = {
    { "Earth laughs in flowers.", "Ralph Waldo Emerson", "Hamatreya" },
    { "God Almighty first planted a garden. And indeed it is the purest of human pleasures.",
      "Francis Bacon", "Of Gardens" },
    { "Where you tend a rose, my lad, a thistle cannot grow.", "Frances Hodgson Burnett",
      "The Secret Garden" },
    { "Heaven is under our feet as well as over our heads.", "Henry David Thoreau", "Walden" },
    { "What is a weed? A plant whose virtues have not yet been discovered.", "Ralph Waldo Emerson",
      "Fortune of the Republic" },
    { "Half a gardener’s proper work is done upon his knees.", "Rudyard Kipling",
      "The Glory of the Garden" },
    { "Though an old man, I am but a young gardener.", "Thomas Jefferson", "letter to Charles Willson Peale, 1811" },
    { "One touch of nature makes the whole world kin.", "William Shakespeare", "Troilus and Cressida" },
    { "What a man needs in gardening is a cast-iron back, with a hinge in it.", "Charles Dudley Warner",
      "My Summer in a Garden" },
    { "If you look the right way, you can see that the whole world is a garden.",
      "Frances Hodgson Burnett", "The Secret Garden" },
    { "I would rather sit on a pumpkin, and have it all to myself, than be crowded on a velvet cushion.",
      "Henry David Thoreau", "Walden" },
    { "Adopt the pace of nature: her secret is patience.", "Ralph Waldo Emerson", "" },
    { "Who loves a garden still his Eden keeps.", "Amos Bronson Alcott", "Tablets" },
    { "Many things grow in the garden that were never sown there.", "Thomas Fuller", "Gnomologia" },
    { "I think that I shall never see a poem lovely as a tree.", "Joyce Kilmer", "Trees" },
    { "No occupation is so delightful to me as the culture of the earth.", "Thomas Jefferson",
      "letter to Charles Willson Peale, 1811" },
    { "And the secret garden bloomed and bloomed and every morning revealed new miracles.",
      "Frances Hodgson Burnett", "The Secret Garden" },
    { "One is nearer God’s heart in a garden than anywhere else on earth.", "Dorothy Frances Gurney",
      "God’s Garden" },
    { "In every walk with nature one receives far more than he seeks.", "John Muir", "Steep Trails" },
    { "Flowers are the sweetest things God ever made and forgot to put a soul into.",
      "Henry Ward Beecher", "Life Thoughts" },
    { "I know a bank where the wild thyme blows.", "William Shakespeare", "A Midsummer Night’s Dream" },
    { "Such gardens are not made by singing “Oh, how beautiful!” and sitting in the shade.",
      "Rudyard Kipling", "The Glory of the Garden" },
    { "He who plants a tree plants a hope.", "Lucy Larcom", "Plant a Tree" },
    { "If you have a garden in your library, nothing will be lacking.", "Cicero", "letter to Varro" },
};
const int k_garden_quotes_n = sizeof k_garden_quotes / sizeof k_garden_quotes[0];
