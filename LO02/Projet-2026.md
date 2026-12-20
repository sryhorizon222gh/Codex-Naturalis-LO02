## Project :hammer:

#### Project 

Dans le cadre de cet UV, vous travaillerez par groupe sur un projet C++ en rapport avec le contenu de votre cours et des TDs.
- Chaque groupe sera formé de 4 à 5 étudiants.
- Vous devrez rendre un livrable le 28 Decembre 2026 à 23h59 au plus tard (!) sur: "Chaoxing Plateform" - Section Homework (作业).

#### Project description:

见微信群发的 pdf: LO02_Projet_A26_.pdf

Video 和 rapport 可以用中文。

#### Forming teams 组队:

非常重要！所有同学必须填写！

https://docs.qq.com/doc/DT1R1RFdJdFRSUHVw


#### 提交项目
- 超星平台-作业-Projet
- 将 pdf文件(文件里面包含视频 或/及 其bilibili链接)、代码文件夹（未压缩），放在同一个文件夹（文件夹命名为 Projet，注意没有 'c' 字母, 'P'字母大写），然后将Projet文件夹压缩成一个 zip 文件（命名为 Projet.zip，注意没有 'c' 字母, 'P'字母大写）。然后上传 zip 文件作为本题的答案即可。
- 每个小组只需要一个人提交就行。小组成员不需要来自同一个TD班级。
- 提交后检查一下网页的显示：

正确示例:
![](img/zhengque.png)

#### UML with Draw.io

Draw.io is very popular in the academy as well as in the industry.

Download the software:
- From GitHub: https://github.com/jgraph/drawio-desktop/releases
- From Baidu: just Baidu search "Draw.io 下载".

Online version: 
- https://app.diagrams.net/

some Q&As
1：项目书写"1~4 人，可选用“精灵卡（L’application devra permettre de jouer des parties de 1 4 joueurs en utilisant Øventuellement les cartes esprits.）"，但我们核对了官方法文/英文规则书和 2024 新版组件表，基础版里并没有"精灵卡"这个组件，也没有规则定义。想确认：
它指的是某个 TD 里定义过的扩展卡吗？还是 espèces （物种）的笔误？还是希望我们自行设计一个"精灵"扩展、用于论证架构可扩展性？它是必做还是可选？
2：关于项目书动作措辞"placement des jetons / choix d'une carte animal / placement d'un animal"
官方基础版规则里没有"放置标记""放置动物"这两个独立动作；标记（jetons）是分数标记，动物（animal）是四大界之一。我们理解为：这三个措辞对应的是通用的"选牌 → 放牌 → 补牌 → 计分"流程，即按官方规则实现。这样理解对吗？

谢谢，你提出的两个问题都很好，说明你认真对照了项目书和官方规则。

关于第一个问题：

我核对了官方基础版的规则和组件。基础版确实没有名为 cartes esprits 的组件。
因此，你们不需要自行设计或实现一套精灵卡，也不需要把它作为必做功能。请以官方基础版规则为准，首先实现完整的单人模式（玩家 vs Tybor）和多人模式。至于项目书中提到的 cartes esprits，目前可以暂时视为一个不明确的可选扩展要求。你们可以在报告中说明这一点，并通过架构设计展示未来如何添加新的卡牌类型或游戏机制。

关于第二个问题：

你的理解基本正确。项目书中的三个动作措辞确实不够准确，应该结合游戏的实际机制理解：

Placement des jetons：玩家在计分轨道上移动自己的计分棋子。

Choix d'une carte animal：从手牌中选择一张卡片。这里不应理解为只能选择动物界的卡片。

Placement d'un animal：将选中的卡片放置到自己的游戏区域，并检查放置是否合法。

所以你可以按照官方规则实现完整的游戏回合，包括选择卡片、检查放置条件、放置卡片、即时计分以及补充手牌。